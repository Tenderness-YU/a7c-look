/* shutter_sfx.c —— 快门音 mod（SMOD v2）
 *
 * 阶段一（今晚目标）：启用时初始化音频栈 + 播一声自测。
 * 阶段二（明天）：hook 快门事件，每按一次快门播一次；菜单里加开关。
 *
 * 与旧 payload（menusfx.c）的区别：
 *   · 不用 dlsym —— 所有音频函数 = libBizFw 基址 + 静态 st_value 偏移
 *     （偏移在 dump/ 与 2.03 固件两版 libBizFw.so 里逐一比对过，完全一致）
 *   · 不挂任何 GOT 钩子 —— 避免和 mlv2 shim 抢 libObj 的 GOT（之前崩过两次）
 *   · 音效数据内嵌（adf_blob.h），不依赖 Fsys / SD
 */
#include <stdint.h>
#include "adf_blob.h"

#define SYS_open   5
#define SYS_close  6
#define SYS_read   3
#define SYS_write  4
#define SYS_lseek  19

static void mzero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; for (uint32_t i = 0; i < n; i++) b[i] = 0; }
static void mcopy(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; for (uint32_t i = 0; i < n; i++) a[i] = b[i]; }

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

/* 所有可写状态：mod 用打包器预留的 bss；独立测试程序用本地数组 */
#ifdef SFX_STANDALONE
static uint8_t g_sfx_bss[24576];
#define SFX_BSS g_sfx_bss
#else
extern uint8_t __smod_bss[] __attribute__((visibility("hidden")));
#define SFX_BSS __smod_bss
#endif
struct sfx_mem {
    uint8_t  dmm[64];
    uint8_t  open_resp[32];
    uint8_t  pmem[48];
    uint8_t  adf[64];
    uint8_t  ch[64];
    uint8_t  mapbuf[8192];
    uint32_t biz;
    uint32_t ready;
    void    *chp;
};
#define M ((volatile struct sfx_mem *)SFX_BSS)

/* ---- 找 libBizFw 基址（读 /proc/self/maps，只取 r-xp 段起始） ---- */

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

static uint32_t find_biz_base(void)
{
    int fd = (int)sc3(SYS_open, (long)"/proc/self/maps", 0, 0);
    if (fd < 0) { logw("maps open fail\n"); return 0; }
    char *buf = (char *)M->mapbuf;      /* 8192 */
    uint32_t lines = 0;
    uint32_t best = 0;
    int carry = 0;                      /* 上次残留的半行长度 */
    for (int iter = 0; iter < 32; iter++) {
        int got = (int)sc3(SYS_read, fd, (long)(buf + carry), 8192 - carry);
        if (got <= 0) break;
        int total = carry + got;
        int last_nl = -1;
        for (int i = total - 1; i >= 0; i--) { if (buf[i] == '\n') { last_nl = i; break; } }
        if (last_nl < 0) { if (total >= 8192) break; carry = total; continue; }
        /* 扫描完整行（每行起始处判前缀） */
        int i = 0;
        while (i <= last_nl) {
            int j = i;
            while (j <= last_nl && buf[j] != '\n') j++;
            lines++;
            /* 行首 8 位是起始地址 */
            if (has_sub(&buf[i], "/libBizFw.so")) {
                uint32_t lo = hex32(&buf[i]);
                if (lo && (!best || lo < best)) best = lo;
            }
            i = j + 1;
        }
        carry = total - (last_nl + 1);
        if (carry > 0 && carry < 256) {
            for (int k = 0; k < carry; k++) buf[k] = buf[last_nl + 1 + k];
        } else {
            carry = 0;
        }
    }
    (void)sc3(SYS_close, fd, 0, 0);
    logw("maps lines="); loghex(lines);
    return best;
}

/* ---- libBizFw 偏移（两个固件版本比对一致） ---- */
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


static int sfx_init(void)
{
    M->biz = find_biz_base();
    logw("biz base="); loghex(M->biz);
    if (!M->biz) return -1;
    uint32_t g_biz = M->biz;

    ctor_fn    adf_ctor  = (ctor_fn)(uintptr_t)((g_biz + OFF_ADF_CTOR) | 1u);
    dtor_fn    adf_dtor  = (dtor_fn)(uintptr_t)((g_biz + OFF_ADF_DTOR) | 1u);
    settab_fn  adf_tab   = (settab_fn)(uintptr_t)((g_biz + OFF_ADF_SETTAB) | 1u);
    setpath_fn adf_path  = (setpath_fn)(uintptr_t)((g_biz + OFF_ADF_SETPATH) | 1u);
    request_fn adf_req   = (request_fn)(uintptr_t)((g_biz + OFF_ADF_REQUEST) | 1u);
    setvol_fn  adf_vol   = (setvol_fn)(uintptr_t)((g_biz + OFF_ADF_SETVOL) | 1u);
    ctor_fn    dmm_ctor  = (ctor_fn)(uintptr_t)((g_biz + OFF_DMM_CTOR) | 1u);
    dtor_fn    dmm_dtor  = (dtor_fn)(uintptr_t)((g_biz + OFF_DMM_DTOR) | 1u);
    alloc_fn   dmm_alloc = (alloc_fn)(uintptr_t)((g_biz + OFF_DMM_ALLOC) | 1u);
    open_fn    dmm_open  = (open_fn)(uintptr_t)((g_biz + OFF_DMM_OPEN) | 1u);
    phyc_ctor_fn phyc    = (phyc_ctor_fn)(uintptr_t)((g_biz + OFF_PHYC_CTOR) | 1u);
    getlog_fn  getlog    = (getlog_fn)(uintptr_t)((g_biz + OFF_PHYC_GETLOG) | 1u);

    struct dmm_alc alc;
    mzero((void *)M->dmm, sizeof(M->dmm));
    mzero(&alc, sizeof(alc));
    dmm_ctor((void *)M->dmm, ADF_UNIT_ID);
    int rc = dmm_alloc((void *)M->dmm, &alc, APP_UNIT_TYPE, 1u, 0u);
    logw("alloc rc="); loghex((uint32_t)rc);
    logw("phy="); loghex(alc.phy_addr);
    logw("size="); loghex(alc.size);
    if (rc != 0 || alc.phy_addr == 0u || alc.size < 4096u) { logw("alloc FAIL\n"); return -2; }

    mzero((void *)M->open_resp, sizeof(M->open_resp));
    rc = dmm_open((void *)M->dmm, (void *)M->open_resp, alc.unit_handle, 0u, 0u);
    dmm_dtor((void *)M->dmm);
    logw("open rc="); loghex((uint32_t)rc);
    if (rc != 0) return -3;

    mzero((void *)M->pmem, sizeof(M->pmem));
    phyc((void *)M->pmem, alc.phy_addr, alc.size, 1, ADF_UNIT_ID);
    uint8_t *va = (uint8_t *)getlog((void *)M->pmem);
    logw("va="); loghex((uint32_t)(uintptr_t)va);
    if (!va) return -4;

    uint32_t len = ADF_BLOB_LEN;
    if (len > alc.size) len = alc.size;
    if (len > 4096u) len = 4096u;          /* 先用 4K 试水，避免超大拷贝踩内存 */
    mcopy(va, ADF_BLOB, len);

    mzero((void *)M->adf, sizeof(M->adf));
    adf_ctor((void *)M->adf, ADF_UNIT_ID);
    rc = adf_tab((void *)M->adf, APP_UNIT_TYPE, alc.unit_handle, 0u, len,
                 (unsigned char)KIND_ID, 6u, 1u);
    adf_dtor((void *)M->adf);
    logw("register rc="); loghex((uint32_t)rc);
    if (rc != 0) return -5;

    mzero((void *)M->ch, sizeof(M->ch));
    adf_ctor((void *)M->ch, ADF_UNIT_ID);
    int v1 = adf_vol((void *)M->ch, 5u, (unsigned char)KIND_ID);
    int p1 = adf_path((void *)M->ch, 3u);
    if (p1 != 0) p1 = adf_path((void *)M->ch, 2u);
    if (p1 != 0) p1 = adf_path((void *)M->ch, 0u);
    logw("vol="); loghex((uint32_t)v1);
    logw("path="); loghex((uint32_t)p1);

    M->chp = (void *)M->ch;
    M->ready = 1u;
    rc = adf_req((void *)M->ch, 1u, 0u, (unsigned char)KIND_ID, 0u);
    logw("play rc="); loghex((uint32_t)rc);
    return 0;
}

int sfx_play(int times)
{
    (void)times;
    if (!M->ready) return -1;
    request_fn adf_req = (request_fn)(uintptr_t)((M->biz + OFF_ADF_REQUEST) | 1u);
    return adf_req(M->chp, 1u, 0u, (unsigned char)KIND_ID, 0u);
}

/* ---- 生命周期 ---- */
int sfx_life(int on)
{
    if (!on) { M->ready = 0u; return 0; }
    if (M->ready) { (void)sfx_play(1); return 0; }
    return sfx_init();
}
