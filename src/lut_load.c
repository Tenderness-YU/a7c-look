/* lut_load.c - 把 bundle 里的全部 LUT 灌进 zvc_fl4，并切到指定槽。
 *
 * 独立 ELF（freestanding，无 libc、无 PLT），zig cc 交叉编译：
 *   sh build_lut_load.sh
 *
 * 用法（相机上）：
 *   ./lut_load <bundle 路径> [起始槽，0 起，默认 0] [灌完切到第几档，0 起，默认 0]
 *
 * 为什么必须整批灌
 * ----------------
 * 内核模块的 catalog 是「事务式」的：begin → 逐条 FD_LOAD → commit。
 * 一旦 commit，目录就封存，再 begin 返回 -16(EBUSY)，只能重启相机。
 * 所以一次开机只能灌一批，且必须在别的 loader（如 zvc_all_sel1.elf）
 * 提交之前做。切换不同 LUT 不再需要重新灌 —— 那只是 FD_APPLY 选槽。
 *
 * 协议（来自 zv-e10-custom-lut/src/fl4_kmod/dyn_look.h 与内核反汇编）：
 *   FD_LOAD    0x7E5C  write(fd, packet, 2048)   内核 copy_from_user 2048 B
 *   FD_APPLY   0x7E5D  write(fd, 中性调参字, slot+1) 选槽（这里 slot 是 0 基，故 +1）
 *   FD_CATALOG 0x7E5E  write(fd, arg, op)        0x100 提交 / 0x101 放弃 /
 *                                                0x102 匹配 / begin=write(fd,0,count)
 */

typedef unsigned char u8;
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned long usize;

#define SYS_EXIT 1
#define SYS_READ 3
#define SYS_WRITE 4
#define SYS_OPEN 5
#define SYS_CLOSE 6

#define FD_LOAD 0x7E5Cu
#define FD_APPLY 0x7E5Du
#define FD_CATALOG 0x7E5Eu
#define CAT_COMMIT 0x100u
#define CAT_ABORT 0x101u
#define CAT_MATCH 0x102u

#define BUNDLE_HEADER 20u
#define ENTRY_V2 2204u
#define ENTRY_V1 2156u
#define MAX_BUNDLE (BUNDLE_HEADER + 40u * ENTRY_V2 + 4u)   /* 2026-12-09：支持单包 37 档 */

#define PKT_SIZE 2048u
#define MAX_SLOT 64u

static u8 g_file[MAX_BUNDLE + 64u];
static u8 g_pkt[PKT_SIZE];

static long sc3(long n, long a, long b, long c)
{
    register long r7 __asm__("r7") = n;
    register long r0 __asm__("r0") = a;
    register long r1 __asm__("r1") = b;
    register long r2 __asm__("r2") = c;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r7), "r"(r1), "r"(r2) : "memory");
    return r0;
}

static usize slen(const char *s) { usize n = 0; while (s[n]) n++; return n; }

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* 读 /setting/zvc/a7c_digest（hex 文本）。热路径 HOT_BEGIN 的 arg 必须等于
 * 内核当前的 catalog_digest，而这个值只有这份记录里有。 */
static u32 read_digest_file(void)
{
    char b[16];
    long fd = sc3(SYS_OPEN, (long)"/setting/zvc/a7c_digest", 0, 0);
    long n;
    u32 v = 0;
    int k = 0, i;
    if (fd < 0) return 0;
    n = sc3(SYS_READ, fd, (long)b, 15);
    sc3(SYS_CLOSE, fd, 0, 0);
    if (n <= 0) return 0;
    for (i = 0; i < (int)n && k < 8; i++) {
        int d = hexval(b[i]);
        if (d < 0) break;
        v = (v << 4) | (u32)d;
        k++;
    }
    return k ? v : 0;
}

#define CAT_HOT_SELECT 0x240u
#define CAT_HOT_COMMIT 0x260u
#define NEUTRAL_ADJ    0x0A04A529u   /* contrast..=9, fade=0, strength10=10 */

static void out(const char *s) { sc3(SYS_WRITE, 1, (long)s, (long)slen(s)); }

static void out_num(long v)
{
    char b[16];
    int i = 15, neg = v < 0;
    unsigned long u = neg ? (unsigned long)(-v) : (unsigned long)v;
    b[i--] = 0;
    if (!u) b[i--] = '0';
    while (u) { b[i--] = (char)('0' + (u % 10)); u /= 10; }
    if (neg) b[i--] = '-';
    out(&b[i + 1]);
}

static u32 le32(const u8 *p)
{
    return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

static void cpy(u8 *d, const u8 *s, u32 n) { for (u32 i = 0; i < n; i++) d[i] = s[i]; }

static int magic_ok(const u8 *p)
{
    static const char M[] = "ZVLOOK01";
    for (int i = 0; i < 8; i++) if (p[i] != (u8)M[i]) return 0;
    return 1;
}

/* 按 zvc_decode_entry() 拼 2048 B packet */
static void decode_entry(const u8 *e, u32 slot)
{
    for (u32 i = 0; i < PKT_SIZE; i++) g_pkt[i] = 0;
    *(u32 *)(g_pkt + 0) = slot;                 /* slot_idx */
    *(u32 *)(g_pkt + 4) = le32(e + 100) & 1u;   /* grid_enabled */
    /* coef[4..7] 中性是 128（内核 neutral = i<4 ? 0 : 128），全 0 会让
     * 色度归零、画面变灰度。coef[0..3] 中性才是 0。 */
    for (u32 i = 0; i < 4; i++) {
        g_pkt[34 + i * 2] = 128;
        g_pkt[35 + i * 2] = 0;
    }
    cpy(g_pkt + 8, e + 112, 18);                /* matrix[9] */
    /* coef[8] @26 与 pad0 @42 保持 0 */
    cpy(g_pkt + 44, e + 148, 384);              /* gamma96[96] */
    cpy(g_pkt + 428, e + 532, 1620);            /* grid1620[405] */
}

static int load_packet(void)
{
    long rc = sc3(SYS_WRITE, FD_LOAD, (long)g_pkt, (long)PKT_SIZE);
    return (int)rc;
}

static int select_slot(u32 slot)
{
    /* FD_APPLY 的缓冲区参数是**打包的调参字**，不是任意值：
     * 内核先跑 zvc_adjust_valid()，要求 contrast/sat/high/shadows ∈[-9,9]、
     * fade ≤9、strength10 ∈[1,10]。传 1 会被解成 strength10=0 → 直接 -22。
     * 这里用中性调参（全 0）+ 强度 10。 */
    u32 w = (u32)(0 + 9)
          | (u32)(0 + 9) << 5
          | (u32)(0 + 9) << 10
          | (u32)(0 + 9) << 15
          | (u32)0 << 20
          | (u32)10 << 24;
    long rc = sc3(SYS_WRITE, FD_APPLY, (long)w, (long)(slot + 1u));
    return (int)rc;
}

int main(int argc, char **argv);

/* 内核 execve 进来的入口：r0=argc 在 [sp]，argv 紧随其后。 */
__attribute__((naked, noreturn)) void _start(void)
{
    __asm__ volatile(
        "ldr  r0, [sp]      \n"
        "add  r1, sp, #4    \n"
        "bl   main          \n"
        "mov  r7, #1        \n"   /* __NR_exit */
        "svc  #0            \n");
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "/setting/zvc/a7c_looks.bin";
    u32 base = 0, pick = 0;
    if (argc > 2) { base = 0; for (char *p = argv[2]; *p >= '0' && *p <= '9'; p++) base = base * 10 + (u32)(*p - '0'); }
    if (argc > 3) { pick = 0; for (char *p = argv[3]; *p >= '0' && *p <= '9'; p++) pick = pick * 10 + (u32)(*p - '0'); }

    out("path="); out(path); out(" base="); out_num((long)base);
    out(" pick="); out_num((long)pick); out("\n");

    long fd = sc3(SYS_OPEN, (long)path, 0, 0);
    if (fd < 0) { out("open fail\n"); return 2; }
    long tot = 0;
    for (;;) {
        if (tot >= (long)sizeof(g_file)) break;
        long r = sc3(SYS_READ, fd, (long)(g_file + tot), (long)sizeof(g_file) - tot);
        if (r == -4) continue;              /* EINTR */
        if (r < 0) { out("read fail\n"); return 2; }
        if (r == 0) break;
        tot += r;
    }
    sc3(SYS_CLOSE, fd, 0, 0);
    out("size="); out_num(tot); out("\n");

    if (tot < (long)BUNDLE_HEADER + 4) { out("too small\n"); return 3; }
    if (!magic_ok(g_file)) { out("bad magic (need ZVLOOK01)\n"); return 3; }

    u32 version = le32(g_file + 8);
    u32 count = le32(g_file + 12);
    u32 stride = le32(g_file + 16);
    out("ver="); out_num((long)version); out(" count="); out_num((long)count);
    out(" stride="); out_num((long)stride); out("\n");

    if (version != 2 || stride != ENTRY_V2) { out("need v2 bundle\n"); return 3; }
    if (!count || count > 40) { out("bad count\n"); return 3; }
    if (tot != (long)(BUNDLE_HEADER + count * stride + 4u)) { out("size mismatch\n"); return 3; }
    if (base + count > MAX_SLOT) { out("slots overflow\n"); return 3; }
    if (pick >= count) { out("pick out of range\n"); return 3; }

    u32 digest = le32(g_file + tot - 4);

    /* 不再用 MATCH 走"已驻留就跳过"：实测两份内容完全不同的 bundle 能算出
     * 同一个 CRC32（39696 B、18216 字节不同，尾部 CRC 都是 bf02c312），
     * 一旦撞上就会误判"已驻留"而不加载，换包等于没换。反过来也一样：
     * 内容相同但 CRC 不同会白灌一次。所以**一律真灌**，几毫秒的代价。 */
    long m = -1;   /* 故意不进 MATCH 分支，保留变量避免下面的判断失效 */
    out("catalog match disabled, force load\n");
    if (m == 0) {
        out("already resident, skip load\n");
    } else {
        /* begin 成功 = 走事务；失败也不放弃，因为刚 insmod 的模块可能
         * 根本不需要事务（catalog 标志未置位时 FD_LOAD 直接可用）。 */
        long b = sc3(SYS_WRITE, FD_CATALOG, 0, (long)count);
        out("catalog begin rc="); out_num(b); out("\n");
        /* 冷路径 begin 在 catalog 已提交时必然 -16。这时改走热事务：
         * HOT_BEGIN 的 arg 必须是内核当前的 catalog_digest。 */
        int hot = 0;
        if (b != 0) {
            u32 oldd = read_digest_file();
            if (oldd) {
                long hb = sc3(SYS_WRITE, FD_CATALOG, (long)oldd,
                              0x200u + (long)count);
                out("hot begin rc="); out_num(hb); out("\n");
                if (hb == 0) { b = 0; hot = 1; }
            }
        }

        int loaded = 0;
        for (u32 i = 0; i < count; i++) {
            decode_entry(g_file + BUNDLE_HEADER + i * stride, base + i);
            int rc = load_packet();
            out("  load["); out_num((long)i); out("] rc="); out_num(rc); out("\n");
            if (rc != 0) break;
            loaded++;
        }
        if (loaded != (int)count) {
            if (b == 0) sc3(SYS_WRITE, FD_CATALOG, 0, CAT_ABORT);
            out("load aborted\n");
            return 5;
        }
        if (b == 0) {
            long c;
            if (hot) {
                long hs = sc3(SYS_WRITE, FD_CATALOG, (long)NEUTRAL_ADJ, CAT_HOT_SELECT);
                out("hot select rc="); out_num(hs); out("\n");
                c = sc3(SYS_WRITE, FD_CATALOG, (long)digest, CAT_HOT_COMMIT);
            } else {
                c = sc3(SYS_WRITE, FD_CATALOG, (long)digest, CAT_COMMIT);
            }
            out("commit rc="); out_num(c); out("\n");
            if (c != 0) { out("commit failed\n"); return 5; }
        } else {
            out("(no catalog transaction; module accepted direct loads)\n");
        }
    }

    int s = select_slot(base + pick);
    out("select rc="); out_num(s); out("\n");
    out(s == 0 ? "OK\n" : "FAILED\n");
    return s == 0 ? 0 : 6;
}
