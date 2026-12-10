/* hires.c —— 超采开关 mod（A7C FW 2.03，SMOD v2）
 *
 * 形态：第 7 页 Mods 里一行「超采 4K」，点开=打补丁，点关=还原。
 * 不画 UI、不挂钩子，只用 /dev/mem 读写那 7 个位点。
 *
 * 4K 超采 = 管线保持原厂（8bit 4:2:0）+ 码率切 150M
 * 需要相机视频档设 4K 30p 才生效。
 */
#include <stdint.h>

typedef unsigned int u32;
typedef unsigned char u8;

#define SYS_open    5
#define SYS_close   6
#define SYS_lseek   19
#define SYS_read    3
#define SYS_write   4

static long sc3(long n, long a, long b, long c)
{
    register long r0 __asm__("r0") = a;
    register long r1 __asm__("r1") = b;
    register long r2 __asm__("r2") = c;
    register long r7 __asm__("r7") = n;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}

static u32 wr_log(const char *s, u32 n)
{
    long f = sc3(SYS_open, (long)"/tmp_bt/mods/hires.log", 0x441, 0644);
    if (f < 0) return 0;
    sc3(SYS_write, f, (long)s, (long)n);
    sc3(SYS_close, f, 0, 0);
    return 1;
}

static void log2(const char *tag, const char *res)
{
    char b[64];
    int i = 0, k;
    for (k = 0; tag[k] && i < 24; k++) b[i++] = tag[k];
    b[i++] = ' ';
    for (k = 0; res[k] && i < 60; k++) b[i++] = res[k];
    b[i++] = '\n';
    wr_log(b, (u32)i);
}

static const char *res_of(int rc) { return (rc == 0) ? "ok" : "fail"; }

static int mem_rd(u32 pa, u8 *buf, u32 n)
{
    long f = sc3(SYS_open, (long)"/dev/mem", 0, 0);
    u32 done = 0;
    if (f < 0) return -1;
    if (sc3(SYS_lseek, f, (long)pa, 0) < 0) { sc3(SYS_close, f, 0, 0); return -2; }
    while (done < n) {
        long r = sc3(SYS_read, f, (long)(buf + done), (long)(n - done));
        if (r <= 0) { sc3(SYS_close, f, 0, 0); return -3; }
        done += (u32)r;
    }
    sc3(SYS_close, f, 0, 0);
    return 0;
}

static int mem_wr(u32 pa, const u8 *buf, u32 n)
{
    long f = sc3(SYS_open, (long)"/dev/mem", 1, 0);
    u32 done = 0;
    if (f < 0) return -1;
    if (sc3(SYS_lseek, f, (long)pa, 0) < 0) { sc3(SYS_close, f, 0, 0); return -2; }
    while (done < n) {
        long r = sc3(SYS_write, f, (long)(buf + done), (long)(n - done));
        if (r <= 0) { sc3(SYS_close, f, 0, 0); return -3; }
        done += (u32)r;
    }
    sc3(SYS_close, f, 0, 0);
    return 0;
}

/* ---- 补丁字节（与 menusfx 的 apply_all 一致）---- */
static const u8 W100[20] = { 0x68,0x20,0x17,0x00,0x07,0x00,0x00,0x00,0xAE,0x2F,0x00,0x00,0x05,0x00,0x00,0x00,0x74,0x19,0x03,0x00 };
static const u8 W150[20] = { 0x9C,0xB0,0x22,0x00,0x07,0x00,0x00,0x00,0x85,0x47,0x00,0x00,0x05,0x00,0x00,0x00,0x2E,0xA6,0x04,0x00 };
static const u8 S_AIC1[6] = { 0x04,0x22,0x12,0x92,0x03,0x32 };
static const u8 P_AIC1[6] = { 0x06,0x22,0x12,0x92,0x01,0x32 };
static const u8 S_AIC2[6] = { 0x04,0x22,0x24,0x92,0x03,0x32 };
static const u8 P_AIC2[6] = { 0x06,0x22,0x24,0x92,0x01,0x32 };
static const u8 S_APL0[8] = { 0x01,0x3B,0x04,0x2B,0x1A,0xD8,0xE5,0x4B };
static const u8 P_APL0[8] = { 0x00,0x2B,0x1B,0xD0,0x01,0x23,0x17,0xE0 };
static const u8 S_IMOLA[26] = { 0x84,0xF8,0x20,0x60,0x84,0xF8,0x21,0x60,0xE3,0x61,0x02,0x23,0x84,0xF8,0x22,0x60,0x84,0xF8,0x23,0x30,0xD5,0xF8,0xB0,0x77,0x00,0x2F };
static const u8 P_IMOLA[26] = { 0x26,0x62,0xD5,0xF8,0xB0,0x77,0x00,0x2F,0x08,0xBF,0x5B,0x00,0xE3,0x61,0x02,0x23,0x84,0xF8,0x23,0x30,0x00,0x2F,0x00,0xBF,0x00,0xBF };
static const u8 S_MP4[42] = { 0xB9,0xF8,0x04,0x30,0xA0,0xF8,0xEA,0x36,0x07,0xF0,0x08,0xF9,0xB9,0xF8,0x08,0x90,0xA0,0xF8,0xEC,0x96,0x07,0xF0,0x02,0xF9,0x00,0x23,0x80,0xF8,0xE8,0x36,0x07,0xF0,0xFD,0xF8,0xB0,0xF8,0xEA,0x86,0x07,0xF0,0xF9,0xF8 };
static const u8 P_MP4[42] = { 0xB9,0xF8,0x04,0x30,0xB9,0xF8,0x08,0x90,0xB3,0xF5,0x70,0x6F,0x04,0xBF,0x40,0xF2,0x80,0x73,0x40,0xF2,0x38,0x49,0xA0,0xF8,0xEA,0x36,0xA0,0xF8,0xEC,0x96,0x98,0x46,0x00,0x23,0x80,0xF8,0xE8,0x36,0x00,0xBF,0x00,0xBF };
static const u8 S_CFG0_PROF[6] = { 0x64,0x33,0x01,0x00,0x05,0x07 };
static const u8 P_CFG0_PROF[6] = { 0x7A,0x33,0x02,0x01,0x04,0x06 };

#define PA_AIC1     0x03971D16u
#define PA_AIC2     0x03971E30u
#define PA_APL0     0x0393C3AAu
#define PA_IMOLA    0x03A11488u
#define PA_MP4      0x0395F700u
#define PA_PROF4K   0x03EA59CDu
#define PA_RATE4K   0x03EA59E0u

static int eq(const u8 *a, const u8 *b, u32 n)
{
    u32 i;
    for (i = 0; i < n; i++) if (a[i] != b[i]) return 0;
    return 1;
}

static int prof_on(void)
{
    u8 b[6];
    if (mem_rd(PA_PROF4K, b, 6) != 0) return -1;
    return eq(b, P_CFG0_PROF, 6) ? 1 : (eq(b, S_CFG0_PROF, 6) ? 0 : -1);
}

static int rate_on(void)
{
    u8 b[20];
    if (mem_rd(PA_RATE4K, b, 20) != 0) return -1;
    return eq(b, W150, 20) ? 1 : (eq(b, W100, 20) ? 0 : -1);
}

/* on=1 打补丁（4K 超采）；on=0 还原 */
static int apply(int on)
{
    int rc = 0;
    rc |= mem_wr(PA_AIC1, on ? S_AIC1 : S_AIC1, 6);      /* 4K 不碰管线 */
    rc |= mem_wr(PA_AIC2, on ? S_AIC2 : S_AIC2, 6);
    rc |= mem_wr(PA_APL0, on ? S_APL0 : S_APL0, 8);
    rc |= mem_wr(PA_IMOLA, on ? S_IMOLA : S_IMOLA, 26);
    rc |= mem_wr(PA_MP4, on ? S_MP4 : S_MP4, 42);
    rc |= mem_wr(PA_PROF4K, S_CFG0_PROF, 6);              /* 4K 保持 4:2:0 */
    rc |= mem_wr(PA_RATE4K, on ? W150 : W100, 20);        /* 码率 */
    return rc;
}

/* mlv2 入口：开/关时会各调一次 */
void hires_life(int on)
{
    int rc, st;
    if (on) {
        rc = apply(1);
        log2("HIRES_ON", res_of(rc));
    } else {
        rc = apply(0);
        log2("HIRES_OFF", res_of(rc));
    }
    st = rate_on();
    log2("HIRES_RATE", st == 1 ? "150M" : (st == 0 ? "100M" : "?"));
}
