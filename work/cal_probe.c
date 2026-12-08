/* cal_probe.c —— 显示管线（VPH）校色表只读探针
 *
 * 目的：在 A7C 的 DRAM 里找「出厂校色模板」。
 * 判据来自 ZV-E10 插件 zvp_color_cal.c：
 *   3x3 色彩矩阵以 Q2.9 定点存放，单位矩阵 = 对角线 0x0200、其余 0
 *   → 18 字节特征： 00 02 00 00 00 00 | 00 00 00 02 00 00 | 00 00 00 00 00 02
 *   矩阵前后应挨着 3×33 点 1D LUT（uint16，首点 0，单调递增，末点 >= 1024）
 *
 * 约束：
 *   · 只读。绝不写 /dev/mem。
 *   · 只扫 /proc/iomem 里标记为 System RAM 的区间（A7C = 0x00000000-0x3FFFFFFF、
 *     0x80000000-0x8FFFFFFF）。ZV-E10 的 0x044Bxxxx 在 A7C 是空洞，读它必崩。
 *   · 结果写 /tmp/jiritsu/cal_hits.txt，最多记 400 条，每条 96 字节上下文。
 */
typedef unsigned int u32;
typedef unsigned char u8;

#define O_RDONLY 0
#define SEEK_SET 0

static long sys3(long n, long a, long b, long c)
{
    register long r0 __asm__("r0") = a;
    register long r1 __asm__("r1") = b;
    register long r2 __asm__("r2") = c;
    register long r7 __asm__("r7") = n;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}
#define SYS_read   3
#define SYS_write  4
#define SYS_open   5
#define SYS_close  6
#define SYS_lseek  19

#define CHUNK (1u << 20)          /* 1 MB */

static u8 g_buf[CHUNK + 64];
static u8 g_out[4096];
static int g_outn;
static int g_fd_out = -1;
static u32 g_hits;

static void flush_out(void)
{
    if (g_outn > 0 && g_fd_out >= 0) {
        sys3(SYS_write, g_fd_out, (long)g_out, g_outn);
        g_outn = 0;
    }
}

static void emit_ch(char c)
{
    if (g_outn >= (int)sizeof(g_out) - 2) flush_out();
    g_out[g_outn++] = (u8)c;
}

static void emit(const char *s)
{
    while (*s) emit_ch(*s++);
}

static void emit_hex(u32 v, int nibbles)
{
    static const char H[] = "0123456789abcdef";
    int i;
    for (i = nibbles - 1; i >= 0; i--) emit_ch(H[(v >> (i * 4)) & 15u]);
}

static void emit_u32(u32 v)
{
    char t[12];
    int i = 11;
    t[i] = 0;
    if (!v) t[--i] = '0';
    while (v) { t[--i] = (char)('0' + (v % 10u)); v /= 10u; }
    emit(t + i);
}

static const u8 UNIT[18] = {
    0x00, 0x02, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x02, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x02
};

static int match_unit(const u8 *p)
{
    int i;
    for (i = 0; i < 18; i++) if (p[i] != UNIT[i]) return 0;
    return 1;
}

static void dump_ctx(u32 pa, const u8 *ctx)
{
    int i;
    emit("HIT ");
    emit_hex(pa, 8);
    emit(" |");
    for (i = 0; i < 96; i++) {
        if ((i & 15) == 0) emit("  ");
        else emit_ch(' ');
        emit_hex(ctx[i], 2);
    }
    emit("\n");
}

static void scan_chunk(u32 base, u32 len)
{
    u32 i;
    for (i = 0; i + 96 <= len; i++) {
        if (g_buf[i] != 0x00 || g_buf[i + 1] != 0x02) continue;
        if (!match_unit(g_buf + i)) continue;
        g_hits++;
        if (g_hits <= 400) dump_ctx(base + i, g_buf + i);
    }
}

static void scan_range(int fd, u32 from, u32 to)
{
    u32 base = from;
    while (base < to) {
        u32 want = to - base;
        long n;
        if (want > CHUNK) want = CHUNK;
        if (sys3(SYS_lseek, fd, (long)base, SEEK_SET) < 0) { base += want; continue; }
        n = sys3(SYS_read, fd, (long)g_buf, (long)want);
        if (n > 0) scan_chunk(base, (u32)n);
        base += want;
    }
}

__attribute__((constructor)) static void cal_probe_main(void)
{
    int fd;
    g_fd_out = (int)sys3(SYS_open, (long)"/tmp/jiritsu/cal_hits.txt", 0x241, 0644);
    if (g_fd_out < 0) return;

    emit("== VPH unit-matrix scan ==\n");
    fd = (int)sys3(SYS_open, (long)"/dev/mem", O_RDONLY, 0);
    if (fd < 0) { emit("ERR open /dev/mem\n"); flush_out(); return; }

    /* 第一遍：只扫前 32MB 测速（全量扫描见第二版） */
    scan_range(fd, 0x00000000u, 0x02000000u);
    sys3(SYS_close, fd, 0, 0);

    emit("TOTAL ");
    emit_u32(g_hits);
    emit("\n");
    flush_out();
    sys3(SYS_close, g_fd_out, 0, 0);
    g_fd_out = -1;
}
