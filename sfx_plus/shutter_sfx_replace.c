/* shutter_preempt.c —— 快门音 mod（SMOD v2），抢占式播放版
 *
 * 在 vendor/shutter_sfx/v11 的骨架上，按 a7c-look 的「完成品配方」补两步：
 *   1) retag：找到相机音频行 kind 0x10610，把 ADF 写进它的物理缓冲
 *   2) 抢占式播放：ObjSystemSound + ObjIf::IssueCommandAsync(0x3410/0x1120)
 * 触发仍是 ObjPin::Send 的 0x200a/0x1026（曝光起点），与快门类型无关。
 *
 * 注意：ADF 数据内嵌（adf_blob.h），长度不得超过 25,600（相机行上限）。
 */
#include <stdint.h>
#include "adf_blob.h"

#define SYS_open   5
#define SYS_close  6
#define SYS_read   3
#define SYS_write  4
#define SYS_lseek  19
#define SYS_mprotect 125

static void mzero(void *p, uint32_t n) { volatile uint8_t *b = (volatile uint8_t *)p; for (uint32_t i = 0; i < n; i++) b[i] = 0; }
static void mcopy(void *d, const void *s, uint32_t n) { volatile uint8_t *a = (volatile uint8_t *)d; const volatile uint8_t *b = (const volatile uint8_t *)s; for (uint32_t i = 0; i < n; i++) a[i] = b[i]; }

static long sc3(long n, long a, long b, long c)
{
    register long r0 __asm__("r0") = a;
    register long r1 __asm__("r1") = b;
    register long r2 __asm__("r2") = c;
    register long r7 __asm__("r7") = n;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}

static void logw(const char *s)
{
    int n = 0;
    while (s[n]) n++;
    int fd = (int)sc3(SYS_open, (long)"/tmp/sfx.log", 0x441, 0644);
    if (fd < 0) return;
    (void)sc3(SYS_write, fd, (long)s, n);
    (void)sc3(SYS_close, fd, 0, 0);
}

static void loghex(uint32_t v)
{
    static const char hx[] = "0123456789abcdef";
    char b[12];
    int p = 0;
    b[p++] = '0'; b[p++] = 'x';
    for (int sh = 28; sh >= 0; sh -= 4) b[p++] = hx[(v >> sh) & 0xfu];
    b[p++] = '\n'; b[p] = 0;
    int fd = (int)sc3(SYS_open, (long)"/tmp/sfx.log", 0x441, 0644);
    if (fd < 0) return;
    (void)sc3(SYS_write, fd, (long)b, p);
    (void)sc3(SYS_close, fd, 0, 0);
}

#ifdef SFX_STANDALONE
static uint8_t g_sfx_bss[32768];
#define SFX_BSS g_sfx_bss
#else
extern uint8_t __smod_bss[] __attribute__((visibility("hidden")));
#define SFX_BSS __smod_bss
#endif

struct sfx_mem {
    uint8_t  sub[16];   /* SMNU option indices written by the core (bss_off=0) */
    uint8_t  dmm[64];
    uint8_t  open_resp[32];
    uint8_t  pmem[48];
    uint8_t  adf[64];
    uint8_t  ch[64];
    char     linebuf[512];
    uint32_t biz;
    uint32_t ready;
    void    *chp;
    uint32_t obj;
    uint32_t slot_send;
    uint32_t slot_sem;
    uint32_t orig_send;
    uint32_t orig_sem;
    uint32_t pending;
    uint32_t calls;
    uint32_t ticks;
    uint32_t last_play_tick;
    uint32_t catmid[24][2];
    uint32_t catcnt[24];
    uint32_t n_cm;
    uint32_t pin_ids[32];
    uint32_t pin_cnt[32];
    uint32_t n_pin;
    /* --- 抢占式播放所需 --- */
    uint32_t dlsym_fn;
    void    *ss_inst;
    uint32_t f_msg_ctor;
    uint32_t f_msg_dtor;
    uint32_t f_msg_addp;
    uint32_t f_prm_ctor;
    uint32_t f_prm_dtor;
    uint32_t f_issue;
    uint32_t adf_len;
    uint32_t retagged;
    uint32_t plays;
    uint32_t last_play_tick2;
    uint32_t sha_bytes_last;
    uint32_t sha_hash_last;
    uint32_t inited;
    uint32_t mech_off;
    uint32_t want_off;
    uint32_t busy;
    uint8_t  cp[30000];
    uint8_t  pagebuf[4096];
};
#define M ((volatile struct sfx_mem *)(((uintptr_t)SFX_BSS + 15u) & ~(uintptr_t)15u))

static uint32_t fnv1a_buf(const void *p, uint32_t n);
static void log_atomic(const char *tag, uint32_t a, uint32_t b, int has_b);
static void save_default(const void *buf, uint32_t n);
static int  mem_wr_phy(uint32_t phys, const void *buf, uint32_t len);
static int  mem_rd_phy(uint32_t phys, void *buf, uint32_t len);
static int  probe_killed(uint32_t klo);
static int  sfx_play(int times);

/* --- 自替换版：菜单点一行就切下一个音效；SHA + 8 行一起写，开机也恢复 --- */
#define FACT_PATH "/setting/a7c_boot/sha_factory.bin"
#define IDX_PATH  "/setting/a7c_boot/sfx_idx.bin"
static const char * const sfx_paths[6] = {
    FACT_PATH,
    "/SOUNDS/ours_shutter.bin",
    "/SOUNDS/SHUTTER1.BIN",
    "/SOUNDS/bingbingbin.bin",
    "/SOUNDS/zagou.bin",
    "/SOUNDS/zyjh.bin"
};
static uint32_t load_u32_file(const char *path) {
    uint32_t v = 0;
    int fd = (int)sc3(SYS_open, (long)path, 0, 0);
    if (fd < 0) return 0;
    long n = sc3(SYS_read, fd, (long)&v, 4);
    (void)sc3(SYS_close, fd, 0, 0);
    return (n == 4) ? v : 0;
}
static void store_u32_file(const char *path, uint32_t v) {
    int fd = (int)sc3(SYS_open, (long)path, 0x241, 0644);
    if (fd < 0) return;
    (void)sc3(SYS_write, fd, (long)&v, 4);
    (void)sc3(118, fd, 0, 0);
    (void)sc3(SYS_close, fd, 0, 0);
}
static uint32_t read_sound_file(const char *path, uint8_t *buf, uint32_t cap) {
    int fd = (int)sc3(SYS_open, (long)path, 0, 0);
    if (fd < 0) return 0;
    uint32_t n = 0;
    for (;;) {
        long r = sc3(SYS_read, fd, (long)(buf + n), (long)(cap - n));
        if (r <= 0) break;
        n += (uint32_t)r;
        if (n >= cap) break;
    }
    (void)sc3(SYS_close, fd, 0, 0);
    if (n < 32u || (n & 31u) != 0u || n > 29440u) return 0;
    return n;
}
static void write_sound_rows(const uint8_t *buf, uint32_t n, int with_sha) {
    uint8_t *page = (uint8_t *)M->pagebuf;
    uint32_t base;
    for (base = 0x04230000u; base < 0x04234000u; base += 4096u) {
        int fd = (int)sc3(SYS_open, (long)"/dev/mem", 0, 0);
        if (fd < 0) return;
        if (sc3(SYS_lseek, fd, (long)base, 0) < 0) { (void)sc3(SYS_close, fd, 0, 0); return; }
        if (sc3(SYS_read, fd, (long)page, 4096) != 4096) { (void)sc3(SYS_close, fd, 0, 0); continue; }
        (void)sc3(SYS_close, fd, 0, 0);
        for (uint32_t i = 0; i + 9u <= 1024u; i++) {
            uint32_t *w = (uint32_t *)(page + i * 4u);
            uint32_t klo;
            if (w[0] != 0x00072317u && w[0] != 0x00070817u) continue;
            klo = w[4] & 0xffu;
            if (klo == 2u) {
                if (with_sha && w[7] >= 0x20000000u && w[7] <= 0x30000000u && w[8] >= n) {
                    (void)mem_wr_phy(w[7], buf, n);
                    (void)mem_wr_phy(base + i * 4u + 12u, &n, 4u);
                }
                continue;
            }
            if (klo != 3u && klo != 8u && klo != 0x0bu && klo != 0x0cu &&
                klo != 0x0du && klo != 0x0eu && klo != 0x0fu && klo != 0x10u) continue;
            if (w[7] < 0x20000000u || w[7] > 0x30000000u) continue;
            if (w[8] < n) continue;
            if (PROBE_MASK && probe_killed(klo)) {
                uint32_t z = 0u;
                (void)mem_wr_phy(base + i * 4u + 12u, &z, 4u);
                continue;
            }
            (void)mem_wr_phy(w[7], buf, n);
            (void)mem_wr_phy(base + i * 4u + 12u, &n, 4u);
        }
    }
}
static void apply_sound_index(uint32_t idx) {
    if (idx >= 6u) idx = 0u;
    uint32_t n = read_sound_file(sfx_paths[idx], (uint8_t *)M->cp, 30000u);
    if (!n) { log_atomic("cyc_err", idx, 0, 1); return; }
    write_sound_rows((const uint8_t *)M->cp, n, 1);
    save_default((const void *)M->cp, n);
    store_u32_file(IDX_PATH, idx);
    log_atomic("cycle", idx, n, 1);
    if (M->ready && M->ss_inst) (void)sfx_play(1);
}
static void cycle_sound(void) {
    uint32_t idx = load_u32_file(IDX_PATH);
    if (idx >= 6u) idx = 0u;
    apply_sound_index((idx + 1u) % 6u);
}

static void save_default(const void *buf, uint32_t n);
static int apply_default(void);

static void log_atomic(const char *tag, uint32_t a, uint32_t b, int has_b)
{
    static const char hx[] = "0123456789abcdef";
    char buf[64];
    int n = 0;
    while (tag[n] && n < 12) { buf[n] = tag[n]; n++; }
    buf[n++] = ' ';
    for (int w = 0; w < (has_b ? 2 : 1); w++) {
        uint32_t v = w ? b : a;
        buf[n++] = '0'; buf[n++] = 'x';
        for (int sh = 28; sh >= 0; sh -= 4) buf[n++] = hx[(v >> sh) & 0xfu];
        buf[n++] = ' ';
    }
    buf[n++] = '\n';
    int fd = (int)sc3(SYS_open, (long)"/tmp/sfx.log", 0x441, 0644);
    if (fd < 0) return;
    (void)sc3(SYS_write, fd, (long)buf, n);
    (void)sc3(118, fd, 0, 0);
    (void)sc3(SYS_close, fd, 0, 0);
}

static int has_sub(const char *s, const char *sub)
{
    for (int i = 0; s[i]; i++) {
        int j = 0;
        while (sub[j] && s[i + j] == sub[j]) j++;
        if (!sub[j]) return 1;
    }
    return 0;
}

static uint32_t hex32(const char *p)
{
    uint32_t v = 0;
    for (int i = 0; i < 8; i++) {
        char c = p[i];
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else break;
        v = (v << 4) | (uint32_t)d;
    }
    return v;
}

static uint32_t find_lib_base(const char *name)
{
    int fd = (int)sc3(SYS_open, (long)"/proc/self/maps", 0, 0);
    if (fd < 0) return 0;
    char *line = (char *)M->linebuf;
    int lp = 0;
    uint32_t best = 0;
    char chunk[256];
    for (;;) {
        int n = (int)sc3(SYS_read, fd, (long)chunk, 256);
        if (n <= 0) break;
        for (int k = 0; k < n; k++) {
            char c = chunk[k];
            if (c == '\n') {
                line[lp] = 0;
                if (lp > 0 && has_sub(line, name)) {
                    uint32_t lo = hex32(line);
                    if (lo && (!best || lo < best)) best = lo;
                }
                lp = 0;
            } else if (lp < 511) {
                line[lp++] = c;
            }
        }
    }
    (void)sc3(SYS_close, fd, 0, 0);
    return best;
}

#define OFF_ADF_CTOR    0x0003ab85u
#define OFF_ADF_DTOR    0x0003a515u
#define OFF_ADF_SETTAB  0x0003b451u
#define OFF_ADF_SETPATH 0x0003b5a9u
#define OFF_ADF_REQUEST 0x0003b6bdu
#define OFF_ADF_SETVOL  0x0003b7e1u
#define OFF_DMM_CTOR    0x00035d1du
#define OFF_DMM_DTOR    0x00035cc9u
#define OFF_DMM_ALLOC   0x00035d8du
#define OFF_DMM_OPEN    0x000360a5u
#define OFF_PHYC_CTOR   0x00031911u
#define OFF_PHYC_GETLOG 0x00031769u

#define ADF_UNIT_ID    0x2bu
#define APP_UNIT_TYPE  0x00070817u
#define KIND_ID        19u
#define INJ_KIND16     0x10610u

typedef void (*ctor_fn)(void *, unsigned short);
typedef void (*dtor_fn)(void *);
typedef int  (*settab_fn)(void *, uint32_t, unsigned short, uint32_t, uint32_t,
                          unsigned char, unsigned char, unsigned char);
typedef int  (*setpath_fn)(void *, unsigned char);
typedef int  (*request_fn)(void *, unsigned char, unsigned char, unsigned char, uint32_t);
typedef int  (*setvol_fn)(void *, unsigned char, unsigned char);
typedef int  (*alloc_fn)(void *, void *, uint32_t, unsigned short, uint32_t);
typedef int  (*open_fn)(void *, void *, unsigned short, unsigned short, uint32_t);
typedef void (*phyc_ctor_fn)(void *, uint32_t, uint32_t, int, uint32_t);
typedef void *(*getlog_fn)(void *);

typedef int  (*getinst_fn)(const char *, int, void **);
typedef void (*ctor2_fn)(void *, uint32_t, uint32_t);
typedef void (*dtor1_fn)(void *);
typedef void (*addp_fn)(void *, uint32_t, const void *);
typedef void (*pctor_fn)(void *, uint32_t);
typedef int  (*issue_fn)(void *, void *);
typedef void *(*dlsym_fn)(void *, const char *);

struct dmm_alc {
    unsigned short flag;
    short ret_code;
    unsigned short unit_handle;
    unsigned short rsv0;
    uint32_t phy_hi;
    uint32_t rsv1;
    uint32_t phy_addr;
    uint32_t size;
};

static int play_ss(void)
{
    unsigned long long mb[16], p0[8], p1[8], p2[8];
    int rc, i;
    ctor2_fn mc = (ctor2_fn)(uintptr_t)M->f_msg_ctor;
    dtor1_fn md = (dtor1_fn)(uintptr_t)M->f_msg_dtor;
    dtor1_fn pd = (dtor1_fn)(uintptr_t)M->f_prm_dtor;
    addp_fn   ma = (addp_fn)(uintptr_t)M->f_msg_addp;
    pctor_fn  pc = (pctor_fn)(uintptr_t)M->f_prm_ctor;
    issue_fn  is = (issue_fn)(uintptr_t)M->f_issue;
    if (!M->ss_inst || !mc || !ma || !pc || !is) return -1;
    mzero(mb, sizeof(mb));
    mzero(p0, sizeof(p0));
    mzero(p1, sizeof(p1));
    mzero(p2, sizeof(p2));
    mc(mb, 0x3410u, 0x1120u);
    pc(p0, 0x42u);
    pc(p1, 1u);
    pc(p2, 0u);
    ma(mb, 0x1000u, p0);
    ma(mb, 0x1001u, p1);
    ma(mb, 0x1002u, p2);
    rc = is(M->ss_inst, mb);
    if (pd) { pd(p2); pd(p1); pd(p0); }
    if (md) md(mb);
    log_atomic("ss_play", (uint32_t)rc, M->plays, 1);
    return rc;
}

static int mem_wr_phy(uint32_t addr, const void *buf, uint32_t n)
{
    long f = sc3(SYS_open, (long)"/dev/mem", 02, 0);
    uint32_t done = 0;
    if (f < 0) return -1;
    if (sc3(SYS_lseek, f, (long)addr, 0) < 0) { sc3(SYS_close, f, 0, 0); return -2; }
    while (done < n) {
        long w = sc3(SYS_write, f, (long)((const char *)buf + done), (long)(n - done));
        if (w <= 0) { sc3(SYS_close, f, 0, 0); return -3; }
        done += (uint32_t)w;
    }
    sc3(SYS_close, f, 0, 0);
    return 0;
}

/* 找到 kind 0x10610 的音频行，把内嵌 ADF 写进它的物理缓冲 */
/* Retag every shutter-family sound row (SHA/KASHA and their _2.._4 variants).
 * Row layout in /dev/mem at 0x04230000..0x04234000:
 *   [0]=memTypeTag(0x72317|0x70817) [1]=id [2]=0 [3]=bytes [4]=kind
 *   [5]=0 [6]=0 [7]=phys [8]=capacity
 * kind low byte: 2=SHA, 3=KASHA, 8=SPOT_KASHA, 0x0b..0x0d=SHA_2..4,
 *                0x0e..0x10=KASHA_2..4
 */
#ifndef PROBE_MASK
#define PROBE_MASK 0u
#endif
static int probe_killed(uint32_t klo)
{
    uint32_t bit = 99u;
    if (klo == 3u) bit = 0; else if (klo == 8u) bit = 1;
    else if (klo == 0x0bu) bit = 2; else if (klo == 0x0cu) bit = 3;
    else if (klo == 0x0du) bit = 4; else if (klo == 0x0eu) bit = 5;
    else if (klo == 0x0fu) bit = 6; else if (klo == 0x10u) bit = 7;
    return bit < 8u && ((PROBE_MASK >> bit) & 1u);
}

static int inject_all(void)
{
    unsigned char page[4096];
    uint32_t base, i;
    uint32_t len = ADF_BLOB_LEN;
    int count = 0;
    for (base = 0x04230000u; base < 0x04234000u; base += 4096u) {
        long f = sc3(SYS_open, (long)"/dev/mem", 02, 0);
        if (f < 0) return -2;
        if (sc3(SYS_lseek, f, (long)base, 0) < 0) { sc3(SYS_close, f, 0, 0); return -2; }
        if (sc3(SYS_read, f, (long)page, 4096) != 4096) { sc3(SYS_close, f, 0, 0); continue; }
        sc3(SYS_close, f, 0, 0);
        for (i = 0; i + 9u <= 1024u; i++) {
            uint32_t *w = (uint32_t *)(page + i * 4u);
            uint32_t k, klo, phys, cap, bytes;
            if (w[0] != 0x00072317u && w[0] != 0x00070817u) continue;
            k = w[4];
            klo = k & 0xffu;
            if (klo != 2u && klo != 3u && klo != 8u &&
                klo != 0x0bu && klo != 0x0cu && klo != 0x0du &&
                klo != 0x0eu && klo != 0x0fu && klo != 0x10u) continue;
                { if (PROBE_MASK && probe_killed(klo)) { uint32_t pz_ = 0u; (void)mem_wr_phy(base + i * 4u + 12u, &pz_, 4u); continue; } }
            phys = w[7];
            cap = w[8];
            bytes = w[3];
            if (phys < 0x20000000u || phys > 0x30000000u) continue;
            if (cap < len || bytes == 0u) continue;
            {
                uint32_t row = base + i * 4u;
                if (mem_wr_phy(phys, ADF_BLOB, len) != 0) return -3;
                if (mem_wr_phy(row + 12u, &len, 4u) != 0) return -4;
                count++;
                log_atomic("inj_row", row, phys, 1);
            }
        }
    }
    if (count == 0) return -5;
    log_atomic("inj_cnt", (uint32_t)count, 0, 0);
    return 0;
}

static int mem_rd_phy(uint32_t addr, void *buf, uint32_t n)
{
    long f = sc3(SYS_open, (long)"/dev/mem", 0, 0);
    uint32_t done = 0;
    if (f < 0) return -1;
    if (sc3(SYS_lseek, f, (long)addr, 0) < 0) { sc3(SYS_close, f, 0, 0); return -2; }
    while (done < n) {
        long r = sc3(SYS_read, f, (long)((char *)buf + done), (long)(n - done));
        if (r <= 0) { sc3(SYS_close, f, 0, 0); return -3; }
        done += (uint32_t)r;
    }
    sc3(SYS_close, f, 0, 0);
    return 0;
}

/* Keep the 8 non-SHA shutter rows in sync with the SHA row (kind 2), which is
 * what the original ShutterSound mod rewrites when the user picks a sound. */
static int sync_sha(void)
{
    unsigned char page[4096];
    uint32_t base, i, sha_bytes = 0, sha_phys = 0;
    for (base = 0x04230000u; base < 0x04234000u; base += 4096u) {
        long f = sc3(SYS_open, (long)"/dev/mem", 0, 0);
        if (f < 0) return -2;
        if (sc3(SYS_lseek, f, (long)base, 0) < 0) { sc3(SYS_close, f, 0, 0); return -2; }
        if (sc3(SYS_read, f, (long)page, 4096) != 4096) { sc3(SYS_close, f, 0, 0); continue; }
        sc3(SYS_close, f, 0, 0);
        for (i = 0; i + 9u <= 1024u; i++) {
            uint32_t *w = (uint32_t *)(page + i * 4u);
            if (w[0] != 0x00072317u && w[0] != 0x00070817u) continue;
            if ((w[4] & 0xffu) != 2u) continue;
            if (w[7] < 0x20000000u || w[7] > 0x30000000u) continue;
            if (w[3] == 0u || w[3] > 29000u) continue;
            sha_bytes = w[3];
            sha_phys = w[7];
        }
    }
    if (!sha_bytes || !sha_phys) return -5;
    if (mem_rd_phy(sha_phys, (void *)M->cp, sha_bytes) != 0) return -6;
    if (sha_bytes == M->sha_bytes_last && M->sha_hash_last == 0u) { /* no change yet */ }
    {
        uint32_t hh = 2166136261u;
        uint32_t k;
        for (k = 0; k < sha_bytes; k++) {
            hh ^= (uint32_t)M->cp[k];
            hh *= 16777619u;
        }
        if (sha_bytes == M->sha_bytes_last && hh == M->sha_hash_last) return 0;
        if (sha_bytes == 1216u) {
            uint32_t zero = 0;
            for (base = 0x04230000u; base < 0x04234000u; base += 4096u) {
                long f = sc3(SYS_open, (long)"/dev/mem", 0, 0);
                if (f < 0) return -2;
                if (sc3(SYS_lseek, f, (long)base, 0) < 0) { sc3(SYS_close, f, 0, 0); return -2; }
                if (sc3(SYS_read, f, (long)page, 4096) != 4096) { sc3(SYS_close, f, 0, 0); continue; }
                sc3(SYS_close, f, 0, 0);
                for (i = 0; i + 9u <= 1024u; i++) {
                    uint32_t *w = (uint32_t *)(page + i * 4u);
                    uint32_t klo;
                    if (w[0] != 0x00072317u && w[0] != 0x00070817u) continue;
                    klo = w[4] & 0xffu;
                    if (klo == 2u) continue;
                    if (klo != 3u && klo != 8u && klo != 0x0bu && klo != 0x0cu && klo != 0x0du &&
                        klo != 0x0eu && klo != 0x0fu && klo != 0x10u) continue;
                        { if (PROBE_MASK && probe_killed(klo)) { uint32_t pz_ = 0u; (void)mem_wr_phy(base + i * 4u + 12u, &pz_, 4u); continue; } }
                    (void)mem_wr_phy(base + i * 4u + 12u, &zero, 4u);
                }
            }
            M->sha_bytes_last = sha_bytes;
            M->sha_hash_last = hh;
            log_atomic("mute", 0, 0, 0);
            return 0;
        }
        {
            for (base = 0x04230000u; base < 0x04234000u; base += 4096u) {
                long f = sc3(SYS_open, (long)"/dev/mem", 0, 0);
                if (f < 0) return -2;
                if (sc3(SYS_lseek, f, (long)base, 0) < 0) { sc3(SYS_close, f, 0, 0); return -2; }
                if (sc3(SYS_read, f, (long)page, 4096) != 4096) { sc3(SYS_close, f, 0, 0); continue; }
                sc3(SYS_close, f, 0, 0);
                for (i = 0; i + 9u <= 1024u; i++) {
                    uint32_t *w = (uint32_t *)(page + i * 4u);
                    uint32_t klo;
                    if (w[0] != 0x00072317u && w[0] != 0x00070817u) continue;
                    klo = w[4] & 0xffu;
                    if (klo == 2u) continue;
                    if (klo != 3u && klo != 8u && klo != 0x0bu && klo != 0x0cu && klo != 0x0du &&
                        klo != 0x0eu && klo != 0x0fu && klo != 0x10u) continue;
                        { if (PROBE_MASK && probe_killed(klo)) { uint32_t pz_ = 0u; (void)mem_wr_phy(base + i * 4u + 12u, &pz_, 4u); continue; } }
                    if (w[7] < 0x20000000u || w[7] > 0x30000000u) continue;
                    if (w[8] < sha_bytes) continue;
                    (void)mem_wr_phy(w[7], (const void *)M->cp, sha_bytes);
                    (void)mem_wr_phy(base + i * 4u + 12u, &sha_bytes, 4u);
                }
            }
        }
        M->sha_bytes_last = sha_bytes;
        M->sha_hash_last = hh;
        log_atomic("sync", sha_bytes, sha_phys, 1);
        save_default((const void *)M->cp, sha_bytes);
        /* the user just picked a sound / changed volume -> play it once (preview) */
        (void)play_ss();
        log_atomic("prev", 0, 0, 0);
        return 0;
    }
    if (0) {
        /* Original module switched off / factory: mute the 8 non-SHA shutter rows */
        uint32_t zero = 0;
        for (base = 0x04230000u; base < 0x04234000u; base += 4096u) {
            long f = sc3(SYS_open, (long)"/dev/mem", 0, 0);
            if (f < 0) return -2;
            if (sc3(SYS_lseek, f, (long)base, 0) < 0) { sc3(SYS_close, f, 0, 0); return -2; }
            if (sc3(SYS_read, f, (long)page, 4096) != 4096) { sc3(SYS_close, f, 0, 0); continue; }
            sc3(SYS_close, f, 0, 0);
            for (i = 0; i + 9u <= 1024u; i++) {
                uint32_t *w = (uint32_t *)(page + i * 4u);
                uint32_t klo;
                if (w[0] != 0x00072317u && w[0] != 0x00070817u) continue;
                klo = w[4] & 0xffu;
                if (klo == 2u) continue;
                if (klo != 3u && klo != 8u && klo != 0x0bu && klo != 0x0cu && klo != 0x0du &&
                    klo != 0x0eu && klo != 0x0fu && klo != 0x10u) continue;
                    { if (PROBE_MASK && probe_killed(klo)) { uint32_t pz_ = 0u; (void)mem_wr_phy(base + i * 4u + 12u, &pz_, 4u); continue; } }
                (void)mem_wr_phy(base + i * 4u + 12u, &zero, 4u);
            }
        }
        M->sha_bytes_last = sha_bytes;
        log_atomic("mute", 0, 0, 0);
        return 0;
    }
    if (mem_rd_phy(sha_phys, (void *)M->cp, sha_bytes) != 0) return -6;
    for (base = 0x04230000u; base < 0x04234000u; base += 4096u) {
        long f = sc3(SYS_open, (long)"/dev/mem", 0, 0);
        if (f < 0) return -2;
        if (sc3(SYS_lseek, f, (long)base, 0) < 0) { sc3(SYS_close, f, 0, 0); return -2; }
        if (sc3(SYS_read, f, (long)page, 4096) != 4096) { sc3(SYS_close, f, 0, 0); continue; }
        sc3(SYS_close, f, 0, 0);
        for (i = 0; i + 9u <= 1024u; i++) {
            uint32_t *w = (uint32_t *)(page + i * 4u);
            uint32_t klo;
            if (w[0] != 0x00072317u && w[0] != 0x00070817u) continue;
            klo = w[4] & 0xffu;
            if (klo == 2u) continue;
            if (klo != 3u && klo != 8u && klo != 0x0bu && klo != 0x0cu && klo != 0x0du &&
                klo != 0x0eu && klo != 0x0fu && klo != 0x10u) continue;
                { if (PROBE_MASK && probe_killed(klo)) { uint32_t pz_ = 0u; (void)mem_wr_phy(base + i * 4u + 12u, &pz_, 4u); continue; } }
            if (w[7] < 0x20000000u || w[7] > 0x30000000u) continue;
            if (w[8] < sha_bytes) continue;
            (void)mem_wr_phy(w[7], (const void *)M->cp, sha_bytes);
            (void)mem_wr_phy(base + i * 4u + 12u, &sha_bytes, 4u);
        }
    }
    M->sha_bytes_last = sha_bytes;
    log_atomic("sync", sha_bytes, sha_phys, 1);
    return 0;
}

#define DEF_PATH "/setting/a7c_boot/sfxdef.bin"

static uint32_t fnv1a_buf(const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    uint32_t h = 2166136261u, i;
    for (i = 0; i < n; i++) { h ^= b[i]; h *= 16777619u; }
    return h;
}

static void save_default(const void *buf, uint32_t n)
{
    long f = sc3(SYS_open, (long)DEF_PATH, 0x241, 0644);
    if (f < 0) { log_atomic("save_err", (uint32_t)f, 0, 0); return; }
    (void)sc3(SYS_write, f, (long)buf, (long)n);
    (void)sc3(118, f, 0, 0);
    (void)sc3(SYS_close, f, 0, 0);
    log_atomic("saved", n, 0, 0);
}

/* load the saved sound and apply it to all 9 shutter rows (default at boot) */
static int apply_default(void)
{
    unsigned char page[4096];
    uint32_t base, i, n = 0;
    long f = sc3(SYS_open, (long)DEF_PATH, 0, 0);
    long r;
    if (f < 0) return -1;
    for (;;) {
        r = sc3(SYS_read, f, (long)((char *)M->cp + n), (long)(30000u - n));
        if (r <= 0) break;
        n += (uint32_t)r;
        if (n >= 30000u) break;
    }
    (void)sc3(SYS_close, f, 0, 0);
    if (n < 32u || (n & 31u) != 0u || n > 29440u) return -2; /* v7f: 允许仅 32 对齐（1824B 的「机械」音是 57 帧×32B，不是 64 对齐） */
    {
        uint32_t sha_phys = 0, sha_bytes = 0;
        for (base = 0x04230000u; base < 0x04234000u; base += 4096u) {
            long g = sc3(SYS_open, (long)"/dev/mem", 0, 0);
            if (g < 0) return -2;
            if (sc3(SYS_lseek, g, (long)base, 0) < 0) { sc3(SYS_close, g, 0, 0); return -2; }
            if (sc3(SYS_read, g, (long)page, 4096) != 4096) { sc3(SYS_close, g, 0, 0); continue; }
            sc3(SYS_close, g, 0, 0);
            for (i = 0; i + 9u <= 1024u; i++) {
                uint32_t *w = (uint32_t *)(page + i * 4u);
                uint32_t klo;
                if (w[0] != 0x00072317u && w[0] != 0x00070817u) continue;
                klo = w[4] & 0xffu;
                /* v7e: 开机把 sfxdef 也写进 SHA 行（机械快门=上次选的音）；
                   注意：原版「快门音效」面板扫描可能失效（未找到缓冲），属试验项 */
                if (klo == 2u) {
                    if (w[7] >= 0x20000000u && w[7] <= 0x30000000u && w[3] > 0u && w[3] <= 29000u) {
                        /* 首次运行时把原厂 SHA(1216B) 留一份，供循环回“原厂”用 */
                        if (w[3] <= sizeof(M->pagebuf)) {
                            int ft = (int)sc3(SYS_open, (long)FACT_PATH, 0, 0);
                            if (ft < 0) {
                                if (mem_rd_phy(w[7], (void *)M->pagebuf, w[3]) == 0) {
                                    int fw = (int)sc3(SYS_open, (long)FACT_PATH, 0x241, 0644);
                                    if (fw >= 0) {
                                        (void)sc3(SYS_write, fw, (long)M->pagebuf, w[3]);
                                        (void)sc3(118, fw, 0, 0);
                                        (void)sc3(SYS_close, fw, 0, 0);
                                    }
                                }
                            } else { (void)sc3(SYS_close, ft, 0, 0); }
                        }
                        if (w[8] >= n) {
                            (void)mem_wr_phy(w[7], (const void *)M->cp, n);
                            (void)mem_wr_phy(base + i * 4u + 12u, &n, 4u);
                            sha_phys = w[7];
                            sha_bytes = n;
                        } else {
                            sha_phys = w[7];
                            sha_bytes = w[3];
                        }
                    }
                    continue;
                }
                if (klo != 3u && klo != 8u && klo != 0x0bu && klo != 0x0cu &&
                    klo != 0x0du && klo != 0x0eu && klo != 0x0fu && klo != 0x10u) continue;
                    { if (PROBE_MASK && probe_killed(klo)) { uint32_t pz_ = 0u; (void)mem_wr_phy(base + i * 4u + 12u, &pz_, 4u); continue; } }
                if (w[7] < 0x20000000u || w[7] > 0x30000000u) continue;
                if (w[8] < n) continue;
                (void)mem_wr_phy(w[7], (const void *)M->cp, n);
                (void)mem_wr_phy(base + i * 4u + 12u, &n, 4u);
            }
        }
        /* record the SHA row as "already synced" so sync_sha() does not treat it
           as a fresh factory row and mute the 8 rows we just filled */
        if (sha_phys && sha_bytes && mem_rd_phy(sha_phys, (void *)M->cp, sha_bytes) == 0) {
            M->sha_bytes_last = sha_bytes;
            M->sha_hash_last = fnv1a_buf((const void *)M->cp, sha_bytes);
        }
    }
    log_atomic("def", n, 0, 0);
    return 0;
}

static uint32_t resolve_sym(dlsym_fn D, const char *name, uint32_t off)
{
    uint32_t a = 0;
    if (D) a = (uint32_t)(uintptr_t)D((void *)0, name);
    if (!a) a = off;
    return a;
}

static int sfx_init(void)
{
    log_atomic("mptr", (uint32_t)(uintptr_t)M, (uint32_t)(((uintptr_t)M) & 15u), 1);
    M->biz = find_lib_base("/libBizFw.so");
    if (!M->biz) { logw("no biz\n"); return -1; }
    log_atomic("biz", M->biz, 0, 0);
    uint32_t g_biz = M->biz;

    dlsym_fn D = 0;
    if (M->obj) {
        uint32_t dsaddr = *(volatile uint32_t *)(uintptr_t)(M->obj + 0x013d46d4u);
        if (dsaddr > 0x10000u) D = (dlsym_fn)(uintptr_t)dsaddr;
    }
    M->dlsym_fn = (uint32_t)(uintptr_t)D;
    ctor_fn    adf_ctor  = (ctor_fn)(uintptr_t)resolve_sym(D, "_ZN17OBJAVBBCBASECLASS5AdfChC1Et", (g_biz + OFF_ADF_CTOR) | 1u);
    dtor_fn    adf_dtor  = (dtor_fn)(uintptr_t)resolve_sym(D, "_ZN17OBJAVBBCBASECLASS5AdfChD1Ev", (g_biz + OFF_ADF_DTOR) | 1u);
    settab_fn  adf_tab   = (settab_fn)(uintptr_t)resolve_sym(D, "_ZN17OBJAVBBCBASECLASS5AdfCh11SysSetTableEjtjjhhh", (g_biz + OFF_ADF_SETTAB) | 1u);
    setpath_fn adf_path  = (setpath_fn)(uintptr_t)resolve_sym(D, "_ZN17OBJAVBBCBASECLASS5AdfCh10SysSetPathEh", (g_biz + OFF_ADF_SETPATH) | 1u);
    request_fn adf_req   = (request_fn)(uintptr_t)resolve_sym(D, "_ZN17OBJAVBBCBASECLASS5AdfCh10SysRequestEhhhj", (g_biz + OFF_ADF_REQUEST) | 1u);
    setvol_fn  adf_vol   = (setvol_fn)(uintptr_t)resolve_sym(D, "_ZN17OBJAVBBCBASECLASS5AdfCh12SysSetVolumeEhh", (g_biz + OFF_ADF_SETVOL) | 1u);
    ctor_fn    dmm_ctor  = (ctor_fn)(uintptr_t)resolve_sym(D, "_ZN17OBJAVBBCBASECLASS5DmmChC1Et", (g_biz + OFF_DMM_CTOR) | 1u);
    dtor_fn    dmm_dtor  = (dtor_fn)(uintptr_t)resolve_sym(D, "_ZN17OBJAVBBCBASECLASS5DmmChD1Ev", (g_biz + OFF_DMM_DTOR) | 1u);
    alloc_fn   dmm_alloc = (alloc_fn)(uintptr_t)resolve_sym(D, "_ZN17OBJAVBBCBASECLASS5DmmCh8allocNewEP17dmm_comp_alc_unitjtj", (g_biz + OFF_DMM_ALLOC) | 1u);
    open_fn    dmm_open  = (open_fn)(uintptr_t)resolve_sym(D, "_ZN17OBJAVBBCBASECLASS5DmmCh4openEP18dmm_comp_open_unitttj", (g_biz + OFF_DMM_OPEN) | 1u);
    phyc_ctor_fn phyc    = (phyc_ctor_fn)(uintptr_t)resolve_sym(D, "_ZN12AvbbcPhycMemC1EjjNS_10CACHE_MODEEj", (g_biz + OFF_PHYC_CTOR) | 1u);
    getlog_fn  getlog    = (getlog_fn)(uintptr_t)resolve_sym(D, "_ZN12AvbbcPhycMem10GetLogAddrEv", (g_biz + OFF_PHYC_GETLOG) | 1u);
    log_atomic("dmm_alloc", (uint32_t)(uintptr_t)dmm_alloc, (g_biz + OFF_DMM_ALLOC) | 1u, 1);
    log_atomic("phyc", (uint32_t)(uintptr_t)phyc, (g_biz + OFF_PHYC_CTOR) | 1u, 1);
    log_atomic("adftab", (uint32_t)(uintptr_t)adf_tab, (g_biz + OFF_ADF_SETTAB) | 1u, 1);
    log_atomic("adfreq", (uint32_t)(uintptr_t)adf_req, (g_biz + OFF_ADF_REQUEST) | 1u, 1);

    /* v4: DmmCh/AdfCh audio unit init removed (unused; playback uses ObjSystemSound) */
    uint32_t len = ADF_BLOB_LEN;

    /* ObjSystemSound 实例解析（复用上面的 dlsym） */
    {
        uint32_t dsaddr = (uint32_t)(uintptr_t)D;
        if (D) {
            getinst_fn gi = (getinst_fn)(uintptr_t)D((void *)0, "_ZN3MWF5ObjIf11GetInstanceEPKciPPv");
            M->f_msg_ctor = (uint32_t)(uintptr_t)D((void *)0, "_ZN3MWF6ObjMsgC1Ejj");
            M->f_msg_dtor = (uint32_t)(uintptr_t)D((void *)0, "_ZN3MWF6ObjMsgD1Ev");
            M->f_msg_addp = (uint32_t)(uintptr_t)D((void *)0, "_ZN3MWF6ObjMsg8AddParamEjRKNS_5ParamE");
            M->f_prm_ctor = (uint32_t)(uintptr_t)D((void *)0, "_ZN3MWF17ParamStd_TemplateIjLNS_5Param4TypeE8EEC1Ej");
            M->f_prm_dtor = (uint32_t)(uintptr_t)D((void *)0, "_ZN3MWF17ParamStd_TemplateIjLNS_5Param4TypeE8EED1Ev");
            M->f_issue    = (uint32_t)(uintptr_t)D((void *)0, "_ZN3MWF5ObjIf17IssueCommandAsyncEPvPNS_6ObjMsgE");
            if (gi) {
                void *inst = 0;
                if (gi("ObjSystemSound", 0, &inst) == 0) M->ss_inst = inst;
            }
            log_atomic("dlsym", dsaddr, (uint32_t)(uintptr_t)M->ss_inst, 1);
        }
    }

    (void)apply_default();
    (void)sync_sha();
    M->ready = 1u;
    M->inited = 1u;
    log_atomic("ready", (uint32_t)len, 0, 0);
    return 0;
}

static int sfx_hooks(void);
static void patch_slot(uint32_t slot, uint32_t fn);
int sfx_play(int times)
{
    (void)times;
    if (!M->ready) return -1;
    if (M->ss_inst && M->f_issue) return play_ss();
    return -1;
}


static int find_sha_row(uint32_t *out_phys, uint32_t *out_bytes)
{
    unsigned char *page = (unsigned char *)M->pagebuf;
    uint32_t base, i;
    for (base = 0x04230000u; base < 0x04234000u; base += 4096u) {
        long g = sc3(SYS_open, (long)"/dev/mem", 0, 0);
        if (g < 0) return -1;
        if (sc3(SYS_lseek, g, (long)base, 0) < 0) { sc3(SYS_close, g, 0, 0); return -1; }
        if (sc3(SYS_read, g, (long)page, 4096) != 4096) { sc3(SYS_close, g, 0, 0); continue; }
        sc3(SYS_close, g, 0, 0);
        for (i = 0; i + 9u <= 1024u; i++) {
            uint32_t *w = (uint32_t *)(page + i * 4u);
            if (w[0] != 0x00072317u && w[0] != 0x00070817u) continue;
            if ((w[4] & 0xffu) != 2u) continue;
            if (w[7] < 0x20000000u || w[7] > 0x30000000u) continue;
            if (w[3] == 0u || w[3] > 29000u) continue;
            *out_phys = w[7];
            *out_bytes = w[3];
            return 0;
        }
    }
    return -2;
}

#define MECH_PATH "/setting/a7c_boot/mech_def.bin"

static void mech_mute(void)
{
    uint32_t phys = 0, bytes = 0, k;
    long f;
    if (M->mech_off) return;
    if (find_sha_row(&phys, &bytes) != 0) { log_atomic("mmute_err", 0, 0, 0); return; }
    if (mem_rd_phy(phys, (void *)M->cp, bytes) != 0) return;
    f = sc3(SYS_open, (long)MECH_PATH, 0x241, 0644);
    if (f >= 0) {
        (void)sc3(SYS_write, f, (long)M->cp, (long)bytes);
        (void)sc3(118, f, 0, 0);
        (void)sc3(SYS_close, f, 0, 0);
    }
    for (k = 0; k < bytes; k++) ((uint8_t *)M->cp)[k] = 0;
    (void)mem_wr_phy(phys, (const void *)M->cp, bytes);
    M->sha_bytes_last = bytes;
    M->sha_hash_last = fnv1a_buf((const void *)M->cp, bytes);
    M->mech_off = 1u;
    log_atomic("mmute", bytes, phys, 1);
}

static void mech_unmute(void)
{
    uint32_t phys = 0, bytes = 0, n = 0;
    long f, r;
    if (!M->mech_off) return;
    if (find_sha_row(&phys, &bytes) != 0) { log_atomic("munmute_err", 0, 0, 0); return; }
    f = sc3(SYS_open, (long)MECH_PATH, 0, 0);
    if (f < 0) return;
    for (;;) {
        r = sc3(SYS_read, f, (long)((char *)M->cp + n), (long)(30000u - n));
        if (r <= 0) break;
        n += (uint32_t)r;
        if (n >= 30000u) break;
    }
    (void)sc3(SYS_close, f, 0, 0);
    if (n != bytes) { log_atomic("munmute_len", n, bytes, 1); return; }
    (void)mem_wr_phy(phys, (const void *)M->cp, bytes);
    M->sha_bytes_last = bytes;
    M->sha_hash_last = fnv1a_buf((const void *)M->cp, bytes);
    M->mech_off = 0u;
    log_atomic("munmute", bytes, phys, 1);
}

int sfx_off(int v);
int sfx_off(int v)
{
    /* completely empty: no logging, no I/O, just return */
    (void)v;
    return 0;
}

int sfx_cfg(int reason, int idx, int val);
int sfx_cfg(int reason, int idx, int val)
{
    log_atomic("cfg", (uint32_t)reason, ((uint32_t)idx << 16) | (uint32_t)val, 1);
    if (reason == 2) apply_sound_index((uint32_t)val);
    return 0;
}

int sfx_life(int on)
{
    log_atomic("life", (uint32_t)on, (uint32_t)(uintptr_t)M, 1);
    if (!on) { M->ready = 0u; return 0; }
    if (M->inited) {
        M->want_off = 0u;
        cycle_sound();
        return 0;
    }
    {
        int rc = sfx_hooks();
        log_atomic("hooks", (uint32_t)rc, 0, 0);
        if (rc) return rc;
    }
    (void)sfx_init();
    log_atomic("life_done", 0, 0, 0);
    return 0;
}

typedef int (*send_fn)(void *self, uint32_t a, void *msg);
typedef int (*sem_fn)(void *a, void *b, void *c, void *d);
static int sfx_sem(void *a, void *b, void *c, void *d);

static void note_pin(uint32_t a)
{
    for (uint32_t i = 0; i < M->n_pin; i++) {
        if (M->pin_ids[i] == a) { M->pin_cnt[i]++; return; }
    }
    if (M->n_pin < 32u) {
        M->pin_ids[M->n_pin] = a;
        M->pin_cnt[M->n_pin] = 1u;
        M->n_pin++;
    }
}

static int sfx_send(void *self, uint32_t a, void *msg)
{
    if (msg && M->obj) {
        uint32_t gc = *(volatile uint32_t *)(uintptr_t)(M->obj + 0x013d477cu);
        if (gc > 0x00100000u) {
            uint32_t (*cat_fn)(const void *) = (uint32_t (*)(const void *))(uintptr_t)gc;
            if (cat_fn(msg) == 0x200au) {
                uint32_t gm = *(volatile uint32_t *)(uintptr_t)(M->obj + 0x013d4ad4u);
                if (gm > 0x00100000u) {
                    uint32_t (*mid_fn)(const void *) = (uint32_t (*)(const void *))(uintptr_t)gm;
                    if (mid_fn(msg) == 0x1026u) { M->pending = 1u; log_atomic("hit", M->ticks, 0, 0); }
                }
            }
        }
    }
    send_fn orig = (send_fn)(uintptr_t)M->orig_send;
    return orig ? orig(self, a, msg) : 0;
}

static void patch_slot(uint32_t slot, uint32_t fn)
{
    if (!slot) return;
    long r = sc3(SYS_mprotect, (long)(slot & ~0xFFFu), 0x1000, 3);
    if (r != 0) { logw("mprotect fail\n"); return; }
    __asm__ volatile("dsb" ::: "memory");
    *(volatile uint32_t *)slot = fn;
    __asm__ volatile("dsb" ::: "memory");
    __asm__ volatile("isb" ::: "memory");
}

static int sfx_sem(void *a, void *b, void *c, void *d)
{
    if (M->slot_send && *(volatile uint32_t *)M->slot_send != ((uint32_t)(uintptr_t)&sfx_send | 1u)) {
        uint32_t cur = *(volatile uint32_t *)M->slot_send;
        if (cur && cur > 0x10000u) M->orig_send = cur;
        patch_slot(M->slot_send, (uint32_t)(uintptr_t)&sfx_send | 1u);
    }
    M->ticks++;
    if (M->pending) {
        M->pending = 0u;
        if (M->ready && !M->mech_off && M->sha_bytes_last != 1216u && (M->ticks - M->last_play_tick) >= 2u) {
            M->last_play_tick = M->ticks;
            M->plays++;
            (void)sfx_play(1);
        }
    }
    if (M->ready &&
        __atomic_exchange_n((uint32_t *)&M->busy, 1u, __ATOMIC_ACQUIRE) == 0u) {
        if (M->want_off != M->mech_off) {
            if (M->want_off) mech_mute(); else mech_unmute();
        }
        if ((M->ticks & 1023u) == 0u) {
            (void)sync_sha();
        }
        __atomic_store_n((uint32_t *)&M->busy, 0u, __ATOMIC_RELEASE);
    }
    sem_fn orig = (sem_fn)(uintptr_t)M->orig_sem;
    return orig ? orig(a, b, c, d) : 0;
}

static int sfx_hooks(void)
{
    if (M->slot_sem) return 0;
    M->obj = find_lib_base("/libObj.so");
    if (!M->obj) return -1;
    /* v5: leave the ObjPin::Send slot alone so the original ShutterSound mod
       can hook it itself (its preview/OK-audition needs that slot). */
    M->slot_send = 0;
    M->slot_sem = M->obj + 0x013d4c0cu;
    M->orig_sem = *(volatile uint32_t *)M->slot_sem;
    if (M->orig_sem < 0x00100000u || M->orig_sem == 0xffffffffu) {
        logw("slot_sem bad\n");
        M->slot_sem = 0;
        return -3;
    }
    patch_slot(M->slot_sem, (uint32_t)(uintptr_t)&sfx_sem | 1u);
    return 0;
}
