/* m7c_sfx25.c - 快门声最终版：AdfCh 注册 kind19 → retag 成 kind16 → 系统音效通道抢占播放
 *
 * 融合三点：
 *   1) AdfCh::SysSetTable 注册 kind 19（成熟稳定，会创建资源行 + 分配物理缓冲）；
 *   2) 数据源：SD 卡 B:/A7Cmod/A7Csound/SHUTTER1.BIN 优先，回退 /tmp/jiritsu/long.adf（内置 Kasha3 短音）；
 *   3) 触发：ObjPin::Send 过滤 0x200a/0x1026（曝光起点，与快门同步）；
 *   4) 播放：ObjSystemSound（系统音效通道，抢占式，连拍每帧一声）。
 *
 * 关键：注册 kind 19 成功后，RTOS 资源表会多一行 kind=0x10613，
 * 把它 retag 成 0x10610（= sid 0x42），系统音效就能直接播我们的音效。
 *
 * 移植上游 m3_sfx13.c 的初始化序列，但**不硬编码偏移**：先 dlsym(RTLD_DEFAULT) 找符号，
 * 找不到再用 A7C 实测的模块内偏移兜底（dump/libBizFw.so 的 st_value）。
 *
 * 序列（与上游一致）：
 *   DmmCh ctor → allocNew(APP_UNIT_TYPE) → open        → 物理页 + 句柄
 *   AvbbcPhycMem ctor(phy,size,cache,unit) → GetLogAddr → 可写虚拟地址
 *   gen_click 生成内置音（ADF：32字节/块，24000Hz，int8）
 *   AdfCh ctor → SysSetTable(注册)
 *   AdfCh ctor(通道) → SysSetVolume → SysSetPath(3→2→0)
 *   SysRequest(1,0,KIND,0)                              → 播一次
 *
 * 只碰音频栈：不挂钩子、不改相机设置、不写非日志文件。
 */
typedef unsigned int u32;
typedef unsigned char u8;

#define SYS_read        3
#define SYS_write       4
#define SYS_open        5
#define SYS_close       6
#define SYS_unlink      10

#define O_WRONLY 01
#define O_CREAT  0100
#define O_APPEND 02000
#define SYS_clock_gettime 263
#define SYS_mprotect      125

#define ADF_UNIT_ID    0x2bu
#define APP_UNIT_TYPE  0x00070817u
#define CUSTOM_KIND_ID 19u

#define CLICK_N 1440u
#define GOT_SHOT     0x013d405cu   /* ObjPin::Send */
#define GOT_DLSYM    0x013d46d4u
#define SYM_SHOT     "_ZN3MWF6ObjPin4SendEjPNS_6ObjMsgE"
#define SYM_CAT      "_ZNK3MWF6ObjMsg13GetCategoryIdEv"
#define SYM_MID      "_ZNK3MWF6ObjMsg12GetMessageIdEv"
#define CAP_CAT      0x200au
#define CAP_MID      0x1026u
#define DEDUPE_MS    25u        /* 曝光消息每帧 1 次；25ms 仅防重入，连拍每帧放行 */

/* 菜单共享状态（my_send 只读，不调 MGR） */
static volatile u32 g_esh_en = 1u;
static volatile u32 g_vol_lv = 1u;

/* A7C 实测偏移（st_value，已含 thumb 位），仅作 dlsym 失败时的兜底 */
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

static long sc3(long n, long a, long b, long c)
{
    register long r7 __asm__("r7") = n;
    register long r0 __asm__("r0") = a;
    register long r1 __asm__("r1") = b;
    register long r2 __asm__("r2") = c;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}

static const char LOGP[] = "/tmp/jiritsu/m3mnuu.log";
static const char FLAG[] = "/tmp/jiritsu/probe_on";
static const char SELF[] = "/tmp/jiritsu/menu4c_look2.so";
/* 盘符自适应：A7C 只有一个槽，但不同固件/插拔顺序下盘符会变（B/A/C/D）。
 * FindFirst 对运行时拼接的路径会返回 0x80003F02，所以路径一律用字面量，
 * 逐个试、记住生效的那个（和 look203.c 的 sd_scan 同一做法）。 */
static const char *const SFX_DIRS[4] = {
    "B:/A7Cmod/A7Csound/*",
    "A:/A7Cmod/A7Csound/*",
    "C:/A7Cmod/A7Csound/*",
    "D:/A7Cmod/A7Csound/*"
};
static const char *const SFX_PRES[4] = {
    "B:/A7Cmod/A7Csound/",
    "A:/A7Cmod/A7Csound/",
    "C:/A7Cmod/A7Csound/",
    "D:/A7Cmod/A7Csound/"
};
static const char *const SFX_DFLT[4] = {
    "B:/A7Cmod/A7Csound/SHUTTER1.BIN",
    "A:/A7Cmod/A7Csound/SHUTTER1.BIN",
    "C:/A7Cmod/A7Csound/SHUTTER1.BIN",
    "D:/A7Cmod/A7Csound/SHUTTER1.BIN"
};
static int g_sfx_drv;
#define INJ_KIND 0x10610u
static int fd = -1;

static void Ws(const char *s)
{
    const char *p = s;
    unsigned n = 0;
    while (p[n]) n++;
    if (fd >= 0) sc3(SYS_write, fd, (long)s, (long)n);
}
static void Whex(u32 v)
{
    char b[11];
    int i;
    b[0] = '0'; b[1] = 'x';
    for (i = 0; i < 8; i++) {
        u32 nib = (v >> ((7 - i) * 4)) & 0xF;
        b[2 + i] = (char)(nib < 10 ? '0' + nib : 'a' + (nib - 10));
    }
    b[10] = 0;
    Ws(b);
}
static void Wdec(u32 v)
{
    char b[12];
    int i = 11;
    b[11] = 0;
    if (!v) { Ws("0"); return; }
    while (v && i > 0) { b[--i] = (char)('0' + v % 10); v /= 10; }
    Ws(b + i);
}
static void Wint(int v)
{
    if (v < 0) { Ws("-"); Wdec((u32)(-v)); }
    else Wdec((u32)v);
}
static void NL(void) { Ws("\n"); }

static void memzero(void *p, unsigned n)
{
    u8 *q = (u8 *)p;
    unsigned i;
    for (i = 0; i < n; i++) q[i] = 0;
}

/* ---- maps ---- */
static char mbuf[196608];
struct seg { u32 lo, hi; };
static struct seg segs[1400];
static int nseg;
static u32 g_obj, g_biz, g_vu2;

static int in_seg(u32 a, u32 len)
{
    int i;
    for (i = 0; i < nseg; i++)
        if (a >= segs[i].lo && a + len <= segs[i].hi) return 1;
    return 0;
}
static u32 hx(const char *p)
{
    u32 v = 0;
    int i;
    for (i = 0; i < 8; i++) {
        char c = p[i];
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else return v;
        v = (v << 4) | (u32)d;
    }
    return v;
}
static int has(const char *p, int len, const char *name)
{
    int nl = 0, k;
    while (name[nl]) nl++;
    for (k = 0; k + nl <= len; k++) {
        int j = 0;
        while (j < nl && p[k + j] == name[j]) j++;
        if (j == nl) return 1;
    }
    return 0;
}
static void parse_maps(void)
{
    long got = 0, r;
    unsigned long i = 0;
    long f = sc3(SYS_open, (long)"/proc/self/maps", 0, 0);
    if (f < 0) return;
    nseg = 0;
    while (got < (long)sizeof(mbuf) - 1) {
        r = sc3(3, f, (long)(mbuf + got), (long)(sizeof(mbuf) - 1 - got));
        if (r <= 0) break;
        got += r;
    }
    sc3(SYS_close, f, 0, 0);
    if (got <= 0) return;
    mbuf[got] = 0;
    while (i < (unsigned long)got) {
        unsigned long s = i;
        int len;
        u32 lo;
        while (i < (unsigned long)got && mbuf[i] != '\n') i++;
        len = (int)(i - s);
        if (i < (unsigned long)got) i++;
        if (len < 20) continue;
        lo = hx(mbuf + s);
        if (!lo) continue;
        {
            u32 hi = hx(mbuf + s + 9);
            /* nseg 必须只在真正写入时自增，否则段数超过 1400 后
             * in_seg() 的 for(i<nseg) 会越界读 segs[]。 */
            if (hi > lo && nseg < 1400) {
                segs[nseg].lo = lo; segs[nseg].hi = hi; nseg++;
            }
        }
        if (!g_obj && has(mbuf + s, len, "/libObj.so")) g_obj = lo;
        if (!g_biz && has(mbuf + s, len, "/libBizFw.so")) g_biz = lo;
        if (!g_vu2 && has(mbuf + s, len, "/viewUnified2.so")) g_vu2 = lo;
    }
}

/* ---- 类型 ---- */
typedef void *(*dlsym_fn)(void *, const char *);
typedef void (*adf_ctor_fn)(void *, unsigned short);
typedef void (*adf_dtor_fn)(void *);
typedef int  (*adf_set_table_fn)(void *, unsigned int, unsigned short, unsigned int,
                                 unsigned int, unsigned char, unsigned char, unsigned char);
typedef int  (*adf_set_path_fn)(void *, unsigned char);
typedef int  (*adf_request_fn)(void *, unsigned char, unsigned char, unsigned char, unsigned int);
typedef int  (*adf_set_vol_fn)(void *, unsigned char, unsigned char);
typedef void (*dmm_ctor_fn)(void *, unsigned short);
typedef void (*dmm_dtor_fn)(void *);
typedef int  (*dmm_alloc_fn)(void *, void *, unsigned int, unsigned short, unsigned int);
typedef int  (*dmm_open_fn)(void *, void *, unsigned short, unsigned short, unsigned int);
typedef void (*phyc_ctor_fn)(void *, unsigned int, unsigned int, int, unsigned int);
typedef void *(*phyc_getlog_fn)(void *);

static adf_ctor_fn      f_adf_ctor;
static adf_dtor_fn      f_adf_dtor;
static adf_set_table_fn f_adf_settable;
static adf_set_path_fn  f_adf_setpath;
static adf_request_fn   f_adf_request;
static adf_set_vol_fn   f_adf_setvol;
static dmm_ctor_fn      f_dmm_ctor;
static dmm_dtor_fn      f_dmm_dtor;
static dmm_alloc_fn     f_dmm_alloc;
static dmm_open_fn      f_dmm_open;
static phyc_ctor_fn     f_phyc_ctor;
static phyc_getlog_fn   f_phyc_getlog;

struct dmm_alc_unit {
    unsigned short flag;
    short ret_code;
    unsigned short unit_handle;
    unsigned short rsv0;
    unsigned int phy_addr_hi;
    unsigned int rsv1;
    unsigned int phy_addr;
    unsigned int size;
};

#define SFX_ONLY 1   /* 只做快门音：永不显示自己的菜单 UI */

__attribute__((visibility("default")))
volatile u32 m7c_sfx_state[32];

typedef int (*shot_fn)(void *self, u32 a, void *msg);
typedef u32 (*getid_fn)(const void *);
typedef int (*sem_fn)(void *, void *, void *, void *);
static shot_fn g_shot_real;
static getid_fn g_cat, g_mid;
static volatile u32 g_pending;
static volatile u32 g_dead;   /* 已自杀：不再干预任何调用 */
static sem_fn g_sem_orig;
static volatile u32 g_ticks;
static volatile u32 g_phy_our;
static volatile u32 g_retagged;
static unsigned char g_adf[32768];
static volatile u32 g_adf_len;
static volatile u32 g_sd_done;    /* SD 探测是否结束（无论成败） */
static volatile u32 g_sd_probe;   /* SD 探测已尝试次数 */
#define INJ_KIND16 0x10610u
static void *g_ch;              /* 已初始化好的 AdfCh 对象 */
static volatile u32 g_last_play_ms;
static volatile int g_plays_fired;

static u32 now_ms2(void);
static volatile u32 g_slot;     /* GOT 槽地址（钩子自检用） */
static int my_send(void *self, u32 a, void *msg);

/* 抄上游 v2.7b/2.7d：懒绑定的动态链接器会把「已解析真身」写回槽位，
 * 覆盖我们的钩子（表现为"只有第一张有声音"）。每次进钩子先自检：
 * 槽位不是我们 → 若已是 libObj 之外的真身就更新转发目标，然后重新挂。 */
static int sfx_muted(void)
{
    long f = sc3(SYS_open, (long)"/tmp/jiritsu/sfx_off", 0, 0);
    if (f >= 0) { sc3(SYS_close, f, 0, 0); return 1; }
    return 0;
}

static void ensure_hook(void)
{
    if (g_dead) return;
    u32 cur;
    if (!g_slot) return;
    cur = *(volatile u32 *)g_slot;
    if (cur == (u32)&my_send) return;
    if (cur && !(cur >= g_obj && cur < g_obj + 0x01300000u))
        g_shot_real = (shot_fn)cur;          /* 已解析的真身，顺手接管 */
    if (sc3(SYS_mprotect, (long)(g_slot & ~0xFFFu), 0x1000, 3) != 0) return;
    __asm__ volatile("dsb" ::: "memory");
    *(volatile u32 *)g_slot = (u32)&my_send;
    __asm__ volatile("dsb" ::: "memory");
    __asm__ volatile("isb" ::: "memory");
    m7c_sfx_state[11] = m7c_sfx_state[11] + 1;   /* 重挂次数 */
}

/* ObjPin::Send 钩子：只识别曝光起点消息，置标志后立刻转调原函数。
 * 钩子内零 syscall、零音频调用（EnterRec 死锁的教训）。 */
static int my_send(void *self, u32 a, void *msg)
{
    ensure_hook();
    if (msg && g_cat && g_mid &&
        g_cat(msg) == CAP_CAT && g_mid(msg) == CAP_MID) {
        /* 「电子快门音」就是总开关：关掉才静音。
         * 不再耦合 proc 0x3a 的电子/机械判定 —— 那需要周期性 GET MGR，
         * 是唯一会让 g_mgr 悬空的调用，值不值得为它冒风险。 */
        if (g_esh_en && !sfx_muted()) g_pending = 1u;
    }
    return g_shot_real ? g_shot_real(self, a, msg) : 0;
}

/* ---- 系统音效播放（抢占式）+ retag ---- */
typedef int  (*getinst_fn)(const char *, int, void **);
typedef void (*ctor2_fn)(void *, u32, u32);
typedef void (*dtor1_fn)(void *);
typedef void (*addp_fn)(void *, u32, const void *);
typedef void (*pctor_fn)(void *, u32);
typedef int  (*issue_fn)(void *, void *);
typedef int  (*fsys_open_fn)(const char *, u32 *, u32);
typedef int  (*fsys_read_fn)(u32, void *, int);
typedef int  (*fsys_close_fn)(u32);
static void *g_ss_inst;
static ctor2_fn f_msg_ctor;
static dtor1_fn f_msg_dtor, f_prm_dtor;
static addp_fn  f_msg_addp;
static pctor_fn f_prm_ctor;
static issue_fn f_issue;
static fsys_open_fn F_Open;
static fsys_read_fn F_Read;
static fsys_close_fn F_Close;
static volatile u32 g_ssid = 0x42u;

/* ---- 连拍策略（/tmp/jiritsu/sfx_burst 三字节，运行时可换，不用重编/重启）----
 *   b0: 优先级 p1（默认 1；试 3 看是否能抢占）
 *   b1: 槽位策略（0=固定 0；1=两声槽交替 0/1）
 *   b2: 每次播放后是否强制重注入（1=是，下一帧前用新缓冲重写 row）
 * 用法（相机上）：
 *   printf '\003\001\000' > /tmp/jiritsu/sfx_burst     # 优先级3 + 双槽交替
 *   rm -f /tmp/jiritsu/sfx_burst                        # 回到默认
 */
static volatile u32 g_b_prio = 1u;
static volatile u32 g_b_slot;
static volatile u32 g_b_reinj;
static volatile u32 g_slot_tog;
static volatile u32 g_play_log = 1u;

static void burst_cfg(void)
{
    unsigned char b[4];
    long f = sc3(SYS_open, (long)"/tmp/jiritsu/sfx_burst", 0, 0);
    long r;
    if (f < 0) { g_b_prio = 1u; g_b_slot = 0u; g_b_reinj = 0u; return; }
    r = sc3(SYS_read, f, (long)b, 3);
    sc3(SYS_close, f, 0, 0);
    if (r >= 1) g_b_prio = (b[0] ? b[0] : 1u);
    if (r >= 2) g_b_slot = (b[1] ? 1u : 0u);
    if (r >= 3) g_b_reinj = (b[2] ? 1u : 0u);
}

static int play_ss(void)
{
    unsigned long long mb[16], p0[8], p1[8], p2[8];
    int rc, i;
    u32 slot = 0u;
    if (!g_ss_inst || !f_msg_ctor || !f_msg_addp || !f_prm_ctor || !f_issue) return -1;
    for (i = 0; i < 16; i++) mb[i] = 0;
    for (i = 0; i < 8; i++) { p0[i] = 0; p1[i] = 0; p2[i] = 0; }
    f_msg_ctor(mb, 0x3410u, 0x1120u);
    f_prm_ctor(p0, g_ssid);
    if (g_b_slot) { slot = (g_slot_tog ^= 1u); }
    f_prm_ctor(p1, g_b_prio);
    f_prm_ctor(p2, slot);
    f_msg_addp(mb, 0x1000u, p0);
    f_msg_addp(mb, 0x1001u, p1);
    f_msg_addp(mb, 0x1002u, p2);
    rc = f_issue(g_ss_inst, mb);
    if (f_prm_dtor) { f_prm_dtor(p2); f_prm_dtor(p1); f_prm_dtor(p0); }
    if (f_msg_dtor) f_msg_dtor(mb);
    if (g_play_log) {
        Ws("play rc="); Wint(rc);
        Ws(" prio="); Wdec(g_b_prio);
        Ws(" slot="); Wdec(slot);
        Ws(" t="); Wdec(now_ms2());
        NL();
    }
    if (g_b_reinj) g_retagged = 0u;
    return rc;
}

static int mem_wr_phy(u32 addr, const void *buf, u32 n)
{
    long f = sc3(SYS_open, (long)"/dev/mem", 02, 0);
    u32 done = 0;
    if (f < 0) return -1;
    if (sc3(19, f, (long)addr, 0) < 0) { sc3(SYS_close, f, 0, 0); return -2; }
    while (done < n) {
        long w = sc3(SYS_write, f, (long)((const char *)buf + done), (long)(n - done));
        if (w <= 0) { sc3(SYS_close, f, 0, 0); return -3; }
        done += (u32)w;
    }
    sc3(SYS_close, f, 0, 0);
    return 0;
}

static unsigned rd_sd_adf(unsigned char *dst, unsigned cap);

/* 找 kind 0x10610 的行，把 g_adf 写进它的物理缓冲，改 bytes 字段。
 * 该行由相机在首次初始化音频子系统时创建，后台低频重试直到找到。 */
/* 音量：ADF 每 32B = [帧头][31 int8 残差]，缩放残差即可改响度（帧头不动） */
static unsigned char g_vol_buf[32768];
static const unsigned char VOL_PCT[3] = { 45u, 70u, 100u };   /* 低/中/高 % */

static void page_render(void);   /* forward */

/* ---------- 超采（码率）位点开关 ---------- */
static int mem_rd_phy(u32 addr, void *buf, u32 n)
{
    long f = sc3(SYS_open, (long)"/dev/mem", 0, 0);
    u32 done = 0;
    if (f < 0) return -1;
    if (sc3(19, f, (long)addr, 0) < 0) { sc3(SYS_close, f, 0, 0); return -2; }
    while (done < n) {
        long r = sc3(3, f, (long)((char *)buf + done), (long)(n - done));
        if (r <= 0) { sc3(SYS_close, f, 0, 0); return -3; }
        done += (u32)r;
    }
    sc3(SYS_close, f, 0, 0);
    return 0;
}

static const unsigned char W50[20] = { 0xC1,0xEB,0x0B,0x00,0x06,0x00,0x00,0x00,0x37,0x39,0x00,0x00,0x04,0x00,0x00,0x00,0x8F,0xD0,0x03,0x00 };
static const unsigned char W100[20] = { 0x68,0x20,0x17,0x00,0x07,0x00,0x00,0x00,0xAE,0x2F,0x00,0x00,0x05,0x00,0x00,0x00,0x74,0x19,0x03,0x00 };
static const unsigned char W150[20] = { 0x9C,0xB0,0x22,0x00,0x07,0x00,0x00,0x00,0x85,0x47,0x00,0x00,0x05,0x00,0x00,0x00,0x2E,0xA6,0x04,0x00 };
static const unsigned char S_AIC1[6] = { 0x04,0x22,0x12,0x92,0x03,0x32 };
static const unsigned char P_AIC1[6] = { 0x06,0x22,0x12,0x92,0x01,0x32 };
static const unsigned char S_AIC2[6] = { 0x04,0x22,0x24,0x92,0x03,0x32 };
static const unsigned char P_AIC2[6] = { 0x06,0x22,0x24,0x92,0x01,0x32 };
static const unsigned char S_APL0[8] = { 0x01,0x3B,0x04,0x2B,0x1A,0xD8,0xE5,0x4B };
static const unsigned char P_APL0[8] = { 0x00,0x2B,0x1B,0xD0,0x01,0x23,0x17,0xE0 };
static const unsigned char S_IMOLA[26] = { 0x84,0xF8,0x20,0x60,0x84,0xF8,0x21,0x60,0xE3,0x61,0x02,0x23,0x84,0xF8,0x22,0x60,0x84,0xF8,0x23,0x30,0xD5,0xF8,0xB0,0x77,0x00,0x2F };
static const unsigned char P_IMOLA[26] = { 0x26,0x62,0xD5,0xF8,0xB0,0x77,0x00,0x2F,0x08,0xBF,0x5B,0x00,0xE3,0x61,0x02,0x23,0x84,0xF8,0x23,0x30,0x00,0x2F,0x00,0xBF,0x00,0xBF };
static const unsigned char S_MP4[42] = { 0xB9,0xF8,0x04,0x30,0xA0,0xF8,0xEA,0x36,0x07,0xF0,0x08,0xF9,0xB9,0xF8,0x08,0x90,0xA0,0xF8,0xEC,0x96,0x07,0xF0,0x02,0xF9,0x00,0x23,0x80,0xF8,0xE8,0x36,0x07,0xF0,0xFD,0xF8,0xB0,0xF8,0xEA,0x86,0x07,0xF0,0xF9,0xF8 };
static const unsigned char P_MP4[42] = { 0xB9,0xF8,0x04,0x30,0xB9,0xF8,0x08,0x90,0xB3,0xF5,0x70,0x6F,0x04,0xBF,0x40,0xF2,0x80,0x73,0x40,0xF2,0x38,0x49,0xA0,0xF8,0xEA,0x36,0xA0,0xF8,0xEC,0x96,0x98,0x46,0x00,0x23,0x80,0xF8,0xE8,0x36,0x00,0xBF,0x00,0xBF };
static const unsigned char S_CFG0_PROF[6] = { 0x64,0x33,0x01,0x00,0x05,0x07 };
static const unsigned char P_CFG0_PROF[6] = { 0x7A,0x33,0x02,0x01,0x04,0x06 };

#define PA_AIC1      0x03971D16u
#define PA_AIC2      0x03971E30u
#define PA_APL0      0x0393C3AAu
#define PA_IMOLA     0x03A11488u
#define PA_MP4       0x0395F700u
#define PA_PROF4K    0x03EA59CDu
#define PA_RATE4K    0x03EA59E0u
static const unsigned char S_HD_PROF[6] = { 0x64,0x29,0x01,0x00,0x05,0x07 };
static const u32 PA_PROFHD[3] = { 0x03EA5E90u, 0x03EA5EF4u, 0x03EA5F58u };
static const u32 PA_RATEHD[3] = { 0x03EA5E7Du, 0x03EA5EE1u, 0x03EA5F45u };

static int bytes_eq(const unsigned char *a, const unsigned char *b, u32 n)
{
    u32 i;
    for (i = 0; i < n; i++) if (a[i] != b[i]) return 0;
    return 1;
}

/* 读 6 字节档位判断某个超采是否开着：1 开 / 0 关 / -1 读不到 */
static int prof_state(u32 pa, const unsigned char *s0)
{
    unsigned char b[6];
    if (mem_rd_phy(pa, b, 6) != 0) return -1;
    if (bytes_eq(b, P_CFG0_PROF, 6)) return 1;
    if (bytes_eq(b, s0, 6)) return 0;
    return -1;
}

/* 统一落盘：共享管线（AIC/APL0/IMOLA）按「任一个开」决定，
 * 4K 与 1080 各自的档位、码率分开；MP4 钳位只在 1080 超采时用。 */
/* 码率状态：20 字节判断 150M / 100M */
static int rate_state(u32 pa)
{
    unsigned char b[20];
    if (mem_rd_phy(pa, b, 20) != 0) return -1;
    if (bytes_eq(b, W150, 20)) return 1;
    if (bytes_eq(b, W100, 20)) return 0;
    return -1;
}

static int apply_all(int on4k, int onhd)
{
    int rc = 0;
    /* 4:2:2 管线只服务 1080 超采：实测它会强制把输出降到 1080p，
     * 所以 4K 超采不碰管线，只提码率（保持 8bit 4:2:0，相机可播）。 */
    rc |= mem_wr_phy(PA_AIC1, onhd ? P_AIC1 : S_AIC1, 6);
    rc |= mem_wr_phy(PA_AIC2, onhd ? P_AIC2 : S_AIC2, 6);
    rc |= mem_wr_phy(PA_APL0, onhd ? P_APL0 : S_APL0, 8);
    rc |= mem_wr_phy(PA_IMOLA, onhd ? P_IMOLA : S_IMOLA, 26);
    rc |= mem_wr_phy(PA_MP4, onhd ? P_MP4 : S_MP4, 42);
    /* 档位：1080 超采时要改成 10bit 4:2:2；4K 超采保持原厂 4:2:0 */
    rc |= mem_wr_phy(PA_PROF4K, onhd ? P_CFG0_PROF : S_CFG0_PROF, 6);
    rc |= mem_wr_phy(PA_RATE4K, on4k ? W150 : W100, 20);
    /* 1080 超采：只动档位，让管线输出 10bit 4:2:2（实测 149M）
     * HD 行不碰 —— 实测改了也无效，且会引起写入错位。 */
    return rc;
}

static void k4_toggle(void)
{
    int on4k = (rate_state(PA_RATE4K) == 1) ? 0 : 1;
    int onhd = (prof_state(PA_PROF4K, S_CFG0_PROF) == 1) ? 1 : 0;
    int rc = apply_all(on4k, onhd);
    Ws(rc == 0 ? "k4 ok\n" : "k4 fail\n");
    page_render();
}

static void hd_toggle(void)
{
    int on4k = (rate_state(PA_RATE4K) == 1) ? 1 : 0;
    int onhd = (prof_state(PA_PROF4K, S_CFG0_PROF) == 1) ? 0 : 1;
    int rc = apply_all(on4k, onhd);
    Ws(rc == 0 ? "hd ok\n" : "hd fail\n");
    page_render();
}
static u32 build_vol_buf(void)
{
    u32 i, n = g_adf_len;
    u32 pct = VOL_PCT[g_vol_lv > 2u ? 2u : g_vol_lv];
    if (n > 32768u) n = 32768u;
    for (i = 0; i < n; i++) {
        if ((i & 31u) == 0u || pct == 100u) {
            g_vol_buf[i] = g_adf[i];
        } else {
            int v = (int)(signed char)g_adf[i];
            v = v * (int)pct / 100;
            if (v > 127) v = 127;
            if (v < -128) v = -128;
            g_vol_buf[i] = (unsigned char)(signed char)v;
        }
    }
    return n;
}

static int inject_kind16(void)
{
    unsigned char page[4096];
    u32 base;
    if (g_adf_len < 64u) return -1;
    for (base = 0x04230000u; base < 0x04234000u; base += 4096u) {
        long f = sc3(SYS_open, (long)"/dev/mem", 02, 0);
        u32 i;
        if (f < 0) return -2;
        if (sc3(19, f, (long)base, 0) < 0) { sc3(SYS_close, f, 0, 0); return -2; }
        if (sc3(3, f, (long)page, 4096) != 4096) { sc3(SYS_close, f, 0, 0); continue; }
        sc3(SYS_close, f, 0, 0);
        for (i = 0; i + 9u <= 1024u; i++) {
            u32 *w = (u32 *)(page + i * 4u);
            if (w[8] != 0x00070817u) continue;
            if (w[3] != INJ_KIND16) continue;
            if (w[6] < 0x20000000u || w[6] > 0x30000000u) continue;
            if (w[7] < g_adf_len) continue;
            {
                u32 row = base + i * 4u;
                u32 phys = w[6];
                u32 nb = build_vol_buf();
                /* 注意：**只能写文件本身的长度**（nb = g_adf_len）。
                 * 曾尝试「补零到 w[7] 容量再写」——w[7] 并不是真实缓冲容量，
                 * 多写 2880 字节会踩坏相邻内存，表现为之后随便一个操作就复位。 */
                if (mem_wr_phy(phys, g_vol_buf, nb) != 0) return -3;
                if (mem_wr_phy(row + 8u, &nb, 4u) != 0) return -4;
                Ws("inj row="); Whex(row); Ws(" phys="); Whex(phys);
                Ws(" len="); Wdec(nb); Ws(" vol="); Wdec((u32)VOL_PCT[g_vol_lv > 2u ? 2u : g_vol_lv]);
                Ws("%"); NL();
                return 0;
            }
        }
    }
    return -5;
}

/* ===== 合并版：从 menu32 借用的前置声明 ===== */
#define SYS_gettid     224
#define MENU_EVENT 0x150100f0u
#define HOLD_MS    800u
#define SYS_mmap2      192

static dlsym_fn g_dlsym_m;


static int comm_is(u32 tid, const char *want)
{
    char p[40], buf[20];
    const char *pre = "/proc/self/task/";
    int i = 0, n, j, k;
    long f;
    while (pre[i]) { p[i] = pre[i]; i++; }
    { char t[12]; int q = 0; u32 v = tid;
      if (!v) t[q++] = '0';
      while (v) { t[q++] = (char)('0' + v % 10); v /= 10; }
      for (j = q - 1; j >= 0; j--) p[i++] = t[j]; }
    { const char *s = "/comm"; j = 0; while (s[j]) p[i++] = s[j++]; }
    p[i] = 0;
    f = sc3(SYS_open, (long)p, 0, 0);
    if (f < 0) return 0;
    n = (int)sc3(3, f, (long)buf, 19);
    sc3(SYS_close, f, 0, 0);
    if (n <= 0) return 0;
    buf[n] = 0;
    for (k = 0; k < n; k++) if (buf[k] == '\n') { buf[k] = 0; break; }
    return has(buf, 20, want);
}

static void *mmap_page(void)
{
    register long r0 __asm__("r0") = 0;
    register long r1 __asm__("r1") = 0x1000;
    register long r2 __asm__("r2") = 3;
    register long r3 __asm__("r3") = 0x22;
    register long r4 __asm__("r4") = -1;
    register long r5 __asm__("r5") = 0;
    register long r7 __asm__("r7") = SYS_mmap2;
    __asm__ volatile("push {r4, r5}\n\tsvc #0\n\tadd sp, sp, #8"
                     : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r7)
                     : "memory");
    if ((int)r0 < 0) return 0;
    return (void *)r0;
}


static const u32 LABEL_ATTR[6] = {
    0x02076000u, 0x0207a00fu, 0x0207a000u, 0x02066027u, 0x02076002u, 0xffffffffu
};

/* ---- 几何（左上原点、像素单位，A/B 校准过） ---- */

static void *(*get_inst)(void);
static void *(*create_layer)(void *, const u32 *);
static u32 (*gen_id)(const char *);
static void (*layer_active)(void *, int);
static void (*layer_clear)(void *, int);
static void (*move_last)(void *);
static void (*panel_ctor)(void *);
static void (*set_layer)(void *, const u32 *);
static void (*set_pos)(void *, const float *);
static void (*set_size)(void *, float, float);
static void (*set_color)(void *, const unsigned char *);
static void (*label_ctor)(void *);
static void (*label_font)(void *, u32);
static void (*label_size)(void *, float, float);
static void (*label_text)(void *, const char *);
static void lab_set(u32 lab, const char *t);

static void *(*key_inst)(void);
static int (*key_status)(void *, int, int, void *);
#define NROWS       5
#define NITEMS      4
#define ROW_Y0      76
#define ROW_STRIDE  52
#define BG_W        420.0f
#define BG_H        480.0f
#define HL_X        10.0f

/* 右侧子菜单 */
#define SUB_X       420.0f
#define SUB_W       180.0f
#define SUB_Y0      70
#define SUB_STRIDE  52
#define SUB_PER_PAGE 3      /* 「当前音效」每页 3 项 + 第 4 格做翻页键 */

typedef int  (*mouse_state_fn)(const void *, unsigned char, unsigned char);
typedef void (*mouse_pos_fn)(const void *, unsigned char, short *, short *);
static mouse_state_fn g_mstate;
static mouse_pos_fn g_mpos;

/* 三套预设：都保持深底白字，这样不用碰文字颜色（运行期改字色还没验证）。 */

struct m7c_theme {
    unsigned char bg[4];
    unsigned char acc[4];
    unsigned char hl[4];
    const char *name;
};
static const struct m7c_theme THEMES[3] = {
    { { 10, 12, 16, 255 }, { 234, 106,  28, 255 }, { 44, 48, 58, 255 }, "\xE5\xA4\x9C\xE8\x89\xB2"        }, /* 夜色 */
    { {  8, 22, 30, 255 }, {   0, 186, 200, 255 }, { 26, 52, 62, 255 }, "\xE6\xB5\xB7\xE6\xB4\x8B"        }, /* 海洋 */
    { { 26, 12, 22, 255 }, { 232,  84, 128, 255 }, { 56, 26, 42, 255 }, "\xE6\xA8\xB1\xE8\x8A\xB1"        }  /* 樱花 */
};
static int g_theme;
static u32 g_bg, g_acc, g_hl;

static u32 g_rowlab[NROWS + 1];
static u32 g_vallab[NROWS + 1];
static char g_buf[9][40];   /* 宫格 9 格 */
static char g_vbuf[9][24];
/* g_val[NROWS] 已删除：行文本改由 item_cur() 实时取值 */
static u32 g_subrow[5], g_sublab[5], g_subp, g_subp4;
/* ===== 九宫格布局 =====
 * 3 列 × 3 行：上 6 格功能，下 3 格固定「上一页 / 下一页 / 关闭」。
 * 坐标用静态表，避免运行期 int->float（softfp 会走 libcall）。 */
static const float TILE_X[3] = { 6.0f, 144.0f, 282.0f };
static const float TILE_Y[3] = { 58.0f, 184.0f, 310.0f };
static u32 g_tile[9], g_tit[9], g_val[9];
static char g_subbuf[4][24];
static int g_sub_open = -1;      /* -1=关闭，否则是正在编辑的主菜单行号 */
static int g_sub_page;           /* 「当前音效」当前页（每页 SUB_PER_PAGE 项） */
static unsigned char g_subbg[4] = { 34, 38, 46, 255 };
static unsigned char g_subpanel_bg[4] = { 20, 23, 30, 255 };
static int g_cur = -1;

/* 不能写 (float)(ROW_Y0 + i*ROW_STRIDE)：运行期 int->float 会调用
 * __aeabi_ui2f，而我们 -nostdlib 没链 libgcc，PLT 槽是空的 → 跳进洞里当场崩。
 * 全部预先算成常量。 */
static const float ROW_LY[NROWS] = { 72.0f, 124.0f, 176.0f, 228.0f, 280.0f };
static const float HL_Y[NROWS]   = { 70.0f, 122.0f, 174.0f, 226.0f, 278.0f };
static const float SUB_LY[5]     = { 74.0f, 126.0f, 178.0f, 230.0f, 282.0f };


/* 返回按钮（右下角，避开触摸死区 x82~383 / y58~415） */
/* 返回按钮必须落在菜单底板内：BG_W=420，BACK_X+BACK_W 不能超 420 */
#define BACK_X   300.0f
#define BACK_Y   380.0f
#define BACK_W   112.0f
#define BACK_H   44.0f
static u32 g_backp, g_backlab;

static void *(*get_layer)(void *, const u32 *);
static u32 g_system, g_layer, g_keys;
static u32 g_layer_id;

/* ===== 合并版新增：5 个功能项 ===== */
struct m7c_item {
    u32 proc;              /* 0 = 内部功能；非 0 = MGR proc */
    const char *name;
    unsigned char nval;
    unsigned char need_exec;
    const char *vals[4];
};

#define ROW_ESH    0
#define ROW_VOL    1
#define ROW_SCAN   2
#define ROW_CUR    3

static const struct m7c_item ITEMS[NITEMS] = {
    { 0u,    "\xE7\x94\xB5\xE5\xAD\x90\xE9\x9F\xB3", 2, 0,
        { "\xE5\xBC\x80", "\xE5\x85\xB3" } },                      /* 电子音 开/关 */
    { 0u,    "\xE5\xBF\xAB\xE9\x97\xA8\xE9\x9F\xB3\xE9\x87\x8F", 3, 0,
        { "\xE4\xBD\x8E", "\xE4\xB8\xAD", "\xE9\xAB\x98" } },       /* 快门音量 低/中/高 */
    { 0u,    "\xE6\x89\xAB\xE6\x8F\x8F\x63\x61\x72\x64", 1, 0,
        { "\xE6\x89\xA7\xE8\xA1\x8C" } },                           /* 扫描SD音效 执行 */
    { 0u,    "\xE5\xBD\x93\xE5\x89\x8D\xE9\x9F\xB3\xE6\x95\x88", 1, 0,
        { "\xE5\x86\x85\xE7\xBD\xAE" } },                           /* 当前音效（动态） */
};

static void save_cfg(void);
static void save_cur(u32 k);
static unsigned rd_local_adf(unsigned char *dst, unsigned cap);

/* 功能状态 */

#define SFX_MAX 8
static char g_sfx_name[SFX_MAX][28];
static volatile u32 g_sfx_cnt;
static void write_sfx_list(void);
static volatile u32 g_sfx_cur;         /* 0 = 内置，1..N = 扫描到的文件 */
static volatile u32 g_scan_done;


static void vol_apply(void)
{
    u32 lv = g_vol_lv;
    if (lv > 2u) lv = 2u;
    m7c_sfx_state[20] = VOL_PCT[lv];
    g_retagged = 0u;                 /* 触发重注入，用新音量重写缓冲 */
}

/* 外部菜单（MenuA7C2）写 sfx_cfg[1] 改音量 -> 这里发现变化就重写缓冲。
 * 原来只在 load_cfg() 启动时读一次，所以菜单改音量完全没反应。*/
static void ext_vol_sync(void)
{
    unsigned char b[8];
    long f, r;
    f = sc3(SYS_open, (long)"/tmp/jiritsu/sfx_cfg", 0, 0);
    if (f < 0) return;
    r = sc3(SYS_read, f, (long)b, 7);
    sc3(SYS_close, f, 0, 0);
    if (r >= 2 && b[1] <= 2u && (u32)b[1] != g_vol_lv) {
        g_vol_lv = (u32)b[1];
        vol_apply();          /* g_retagged=0 -> 下一个注入周期用新音量重写 */
        Ws("ext vol="); Wdec(g_vol_lv); Ws(" "); Wdec((u32)VOL_PCT[g_vol_lv]); Ws("%\n");
    }
}

/* 扫描 B:/A7Cmod/A7Csound 下的 *.BIN：文件名从 finddata 里取（ASCII 串扫描） */
static unsigned char g_fd[0x828];
typedef u32 (*findfirst_fn)(const char *, u32, void *);   /* 第二参数是值 */
typedef u32 (*findnext_fn)(void *);   /* 只有一个参数：findinfo */
static findfirst_fn F_FindFirst;
static findnext_fn  F_FindNext;

static int name_from_fd(const unsigned char *fd, char *out, int cap)
{
    int i, k = 0;
    /* 取 finddata 里最靠后的、形如 *.BIN 的可打印串 */
    for (i = 0; i + 4 < 0x828; i++) {
        if (fd[i] >= 0x20 && fd[i] < 0x7f) {
            int j = i, n = 0;
            char tmp[32];
            while (j < 0x828 && fd[j] >= 0x20 && fd[j] < 0x7f && n < 31) {
                tmp[n++] = (char)fd[j]; j++;
            }
            tmp[n] = 0;
            /* 含 .BIN（大小写不敏感）就用它 */
            {
                int q;
                for (q = 0; q + 4 <= n; q++) {
                    if (tmp[q] == '.') {
                        char c1 = tmp[q+1] | 0x20, c2 = tmp[q+2] | 0x20, c3 = tmp[q+3] | 0x20;
                        if (c1 == 'b' && c2 == 'i' && c3 == 'n') {
                            int m;
                            for (m = 0; m <= n && k < cap - 1; m++) out[k++] = tmp[m];
                            out[k] = 0;
                            return 1;
                        }
                    }
                }
            }
            i = j;
        }
    }
    return 0;
}

static void sfx_scan(void)
{
    u32 i;
    int rc;
    g_sfx_cnt = 0;
    g_scan_done = 0;
    if (!F_FindFirst) { return; }
    for (i = 0; i < 0x828; i++) g_fd[i] = 0;
    rc = -1;
    for (i = 0; i < 4; i++) {
        u32 k;
        for (k = 0; k < 0x828; k++) g_fd[k] = 0;
        /* 第二参数是**值**不是指针；0x80 = 只要文件（见 look203.c 反汇编注释） */
        rc = (int)F_FindFirst(SFX_DIRS[i], 0x80u, g_fd);
        if (rc == 0) { g_sfx_drv = (int)i; break; }
    }
    if (rc != 0) { g_scan_done = 1; return; }
    {
        int guard = 0;
        for (;;) {
            char nm[28];
            int got = name_from_fd(g_fd, nm, 28);
            if (got) {
                            if (g_sfx_cnt < SFX_MAX) {
                    u32 c = g_sfx_cnt;
                    int q;
                    for (q = 0; q < 28; q++) g_sfx_name[c][q] = nm[q];
                    g_sfx_cnt = c + 1;
                }
            }
            if (++guard > 24) break;
            /* 绝不清零 g_fd —— FindNext 靠它保存的遍历状态继续下一条。
             * 清零 = 永远只能看到目录里的第一个文件（这个 bug 在音效模块里
             * 存在了很久，导致 MANBO.BIN 之类后加的文件永远不显示）。 */
            if ((int)F_FindNext(g_fd) != 0) break;
        }
    }
    g_scan_done = 1;
    Ws("n="); Wdec(g_sfx_cnt); NL();
    write_sfx_list();
}

/* ADF 每帧 32 字节（1 字节头 + 31 字节 int8 残差）。
 * 前导静音的帧残差全接近 0 —— 把它们跳掉，声音就立刻出来。
 * 内置音（用户原始录音）前面有 98.9ms 空白，实测「响得比快门晚 100ms」；
 * 尾部静音也削掉大部分，能缩短占住音频单元的时间（连拍关键）。
 * 阈值保守（|v|<=6 算静音），首尾各留余量，最多各跳 150/100 帧。 */
static void adf_trim(void)
{
    u32 frames = g_adf_len / 32u, f, i, skip = 0, cut = 0;
    if (g_adf_len < 256u) return;
    if (frames > 200u) frames = 200u;
    for (f = 0; f < frames; f++) {
        int loud = 0;
        for (i = 1; i < 32u; i++) {
            int v = (int)(signed char)g_adf[f * 32u + i];
            if (v > 6 || v < -6) { loud = 1; break; }
        }
        if (loud) break;
        skip = f + 1u;
    }
    if (skip > 2u) skip -= 2u; else skip = 0;
    if (skip) {
        u32 off = skip * 32u, n = g_adf_len - off;
        for (i = 0; i < n; i++) g_adf[i] = g_adf[off + i];
        g_adf_len = n;
    }
    frames = g_adf_len / 32u;
    if (frames > 120u) frames = 120u;
    for (f = 0; f < frames; f++) {
        u32 fr = g_adf_len / 32u - 1u - f;
        int loud = 0;
        for (i = 1; i < 32u; i++) {
            int v = (int)(signed char)g_adf[fr * 32u + i];
            if (v > 6 || v < -6) { loud = 1; break; }
        }
        if (loud) break;
        cut = f + 1u;
    }
    if (cut > 24u) cut -= 24u; else cut = 0;   /* 尾部留 ~32ms 自然衰减 */
    if (cut) g_adf_len -= cut * 32u;
    if ((skip || cut) && g_adf_len >= 256u) {
        Ws("trim lead="); Wdec(skip); Ws(" tail="); Wdec(cut);
        Ws(" len="); Wdec(g_adf_len); NL();
    }
}

/* 切换到第 k 个 SD 音效（k=0 内置，k>=1 取 g_sfx_name[k-1]） */
static int sfx_switch(u32 k)
{
    char path[64];
    const char *pre = SFX_PRES[g_sfx_drv];
    int i = 0, j;
    unsigned n;
    if (k == 0u) {
        /* 内置：重读 long.adf */
        n = rd_local_adf(g_adf, 32768u);
        if (n < 64u) { Ws("switch: 内置缺失\n"); return -1; }
        g_adf_len = n; g_sfx_cur = 0u;
        adf_trim();
        g_retagged = 0u;
        save_cur(0u);
        Ws("switch -> 内置\n");
        return 0;
    }
    if (k > g_sfx_cnt) return -1;
    while (pre[i]) { path[i] = pre[i]; i++; }
    for (j = 0; g_sfx_name[k - 1u][j] && i < 60; j++) path[i++] = g_sfx_name[k - 1u][j];
    path[i] = 0;
    {
        u32 h = 0;
        int rc, total = 0;
        if (!F_Open) return -1;
        rc = F_Open(path, &h, 1u);
        Ws("switch open "); Ws(path); Ws(" rc="); Wint(rc); NL();
        if (rc != 0 || !h) return -1;
        while (total < 32768) {
            int r = F_Read(h, g_adf + total, 32768 - total);
            if (r <= 0) break;
            total += r;
        }
        F_Close(h);
        if (total < 64) return -1;
        g_adf_len = (u32)total;
        g_sfx_cur = k;
        adf_trim();
        g_retagged = 0u;              /* 触发重新注入 */
        save_cur(k);
        Ws("switch -> "); Ws(g_sfx_name[k - 1u]); Ws(" len="); Wdec(g_adf_len); NL();
        return 0;
    }
}

/* ---------- 对焦包围参数（二级菜单） ---------- */
static void toggle_ui(void);   /* 后面才定义 */
static int g_bkt_n = 15;
static int g_bkt_step = 2;
static int g_bkt_wait = 1500;
static int g_bkt_delay = 3000;   /* 点「开始」后的倒计时 ms */

static void app_num(char *d, int v)
{
    char t[8];
    int i = 0, j = 0;
    if (v <= 0) { d[0] = '0'; d[1] = 0; return; }
    while (v > 0 && i < 7) { t[i++] = (char)('0' + v % 10); v /= 10; }
    while (i > 0) d[j++] = t[--i];
    d[j] = 0;
}

static void bkt_sub_text(int k, char *d)
{
    int q = 0;
    const char *p;
    if (k == 0)      p = "张数 ";
    else if (k == 1) p = "步进 ";
    else if (k == 2) p = "间隔 ";
    else if (k == 3) p = "倒计时 ";
    else             p = "开始";
    while (*p) d[q++] = *p++;
    if (k == 0) { app_num(d + q, g_bkt_n); }
    else if (k == 1) { app_num(d + q, g_bkt_step); }
    else if (k == 2) {
        app_num(d + q, g_bkt_wait / 1000);
        while (d[q]) q++;
        d[q++] = '.';
        d[q++] = (char)('0' + (g_bkt_wait / 100) % 10);
        d[q++] = 's';
        d[q] = 0;
    }
    else if (k == 3) {
        app_num(d + q, g_bkt_delay / 1000);
        while (d[q]) q++;
        d[q++] = 's';
        d[q] = 0;
    }
}

static void bkt_start(void)
{
    long f;
    int n = 0;
    char b[24];
    app_num(b + n, g_bkt_n);     while (b[n]) n++;
    b[n++] = ',';
    app_num(b + n, g_bkt_step);  while (b[n]) n++;
    b[n++] = ',';
    b[n++] = '9'; b[n++] = '0'; b[n++] = '0';
    b[n++] = ',';
    app_num(b + n, g_bkt_wait);  while (b[n]) n++;
    b[n++] = ',';
    app_num(b + n, g_bkt_delay); while (b[n]) n++;
    sc3(SYS_unlink, (long)"/tmp/jiritsu/bkt", 0, 0);
    f = sc3(SYS_open, (long)"/tmp/jiritsu/bkt", 0x241, 0644);
    if (f < 0) return;
    sc3(SYS_write, f, (long)b, (long)n);
    sc3(SYS_close, f, 0, 0);
}

/* 菜单操作：i=行 k=选项 */
static void do_set(int i, int nv)
{
    if (i == ROW_ESH) {
        g_esh_en = (nv == 0) ? 1u : 0u;
        m7c_sfx_state[21] = g_esh_en;
        save_cfg();
        Ws("ESH -> "); Wdec(g_esh_en); NL();
        return;
    }
    if (i == ROW_VOL) {
        g_vol_lv = (u32)nv;
        save_cfg();
        vol_apply();
        return;
    }
    if (i == ROW_SCAN) {
        sfx_scan();
        g_retagged = g_retagged;   /* 不动注入 */
        return;
    }
    if (i == ROW_CUR) {
        sfx_switch((u32)nv);
        return;
    }
    /* 所有功能项都已自实现（ESH/VOL/SCAN/CUR），不再走 MGR proc。
     * 原来这里还有一条 SET/EXEC 分支，但 ITEMS[].proc 全是 0，永不执行，
     * 已随借壳死代码一起删除。 */
}

/* ===== 持久化（/tmp 是 vfat，跨重启保留） ===== */
static const char CFGP[] = "/tmp/jiritsu/sfx_cfg";
static const char CURP[] = "/tmp/jiritsu/sfx_cur";

static void save_cfg(void)
{
    static const int W[5] = { 800, 1200, 1500, 2000, 2500 };
    static const int D[4] = { 1000, 3000, 5000, 8000 };
    long f = sc3(SYS_open, (long)CFGP, 0x241, 0644);
    unsigned char b7[7];
    int i, wi = 1, di = 1;
    if (f < 0) return;
    for (i = 0; i < 5; i++) if (W[i] == g_bkt_wait)  wi = i;
    for (i = 0; i < 4; i++) if (D[i] == g_bkt_delay) di = i;
    b7[0] = (unsigned char)g_esh_en;
    b7[1] = (unsigned char)g_vol_lv;
    b7[2] = (unsigned char)g_theme;
    b7[3] = (unsigned char)(g_bkt_n > 0 ? g_bkt_n : 15);
    b7[4] = (unsigned char)(g_bkt_step > 0 ? g_bkt_step : 2);
    b7[5] = (unsigned char)wi;
    b7[6] = (unsigned char)di;
    sc3(SYS_write, f, (long)b7, 7);
    sc3(SYS_close, f, 0, 0);
}

static void load_cfg(void)
{
    static const int W[5] = { 800, 1200, 1500, 2000, 2500 };
    static const int D[4] = { 1000, 3000, 5000, 8000 };
    long f = sc3(SYS_open, (long)CFGP, 0, 0);
    unsigned char b[8];
    long r;
    if (f < 0) return;
    r = sc3(SYS_read, f, (long)b, 7);
    sc3(SYS_close, f, 0, 0);
    if (r >= 1 && b[0] <= 1u) g_esh_en = b[0];
    if (r >= 2 && b[1] <= 2u) g_vol_lv = b[1];
    if (r >= 3 && b[2] <= 2u) g_theme  = b[2];
    if (r >= 4 && b[3] >= 5u && b[3] <= 30u) g_bkt_n = (int)b[3];
    if (r >= 5 && b[4] >= 1u && b[4] <= 7u)  g_bkt_step = (int)b[4];
    if (r >= 6 && b[5] <= 4u) g_bkt_wait  = W[b[5]];
    if (r >= 7 && b[6] <= 3u) g_bkt_delay = D[b[6]];
}

static void save_cur(u32 k)
{
    long f = sc3(SYS_open, (long)CURP, 0x241, 0644);
    if (f < 0) return;
    if (k >= 1u && k <= g_sfx_cnt) {
        u32 i = 0;
        while (i < 27u && g_sfx_name[k - 1u][i]) i++;
        if (i) sc3(SYS_write, f, (long)g_sfx_name[k - 1u], (long)i);
    }
    sc3(SYS_close, f, 0, 0);
}

static int load_cur_name(char *out, int cap)
{
    long f = sc3(SYS_open, (long)CURP, 0, 0);
    long r;
    if (f < 0) return 0;
    r = sc3(SYS_read, f, (long)out, (long)(cap - 1));
    sc3(SYS_close, f, 0, 0);
    if (r <= 0) return 0;
    out[r] = 0;
    return 1;
}

static int same_name(const char *a, const char *b)
{
    while (*a && *b) { if (*a != *b) return 0; a++; b++; }
    return (*a == 0 && *b == 0);
}

/* SD 就绪后：按记录恢复上次选中；无记录则用第 1 个文件 */
static void write_sfx_list(void)
{
    long f = sc3(SYS_open, (long)"/tmp/jiritsu/sfx_list.txt", 0x241, 0644);
    if (f < 0) return;
    u32 i;
    const char *z = "0\n";
    sc3(SYS_write, f, (long)z, 2);
    for (i = 0; i < g_sfx_cnt; i++) {
        const char *nm = g_sfx_name[i];
        int k = 0; while (k < 27 && nm[k]) k++;
        sc3(SYS_write, f, (long)nm, (long)k);
        sc3(SYS_write, f, (long)"\n", 1);
    }
    sc3(SYS_close, f, 0, 0);
}

static void write_sfx_list(void);
static void restore_cur(void)
{
    char nm[28];
    u32 i;
    if (g_sfx_cnt == 0u) return;
    /* 注意：记录文件存在但内容为空（上一版写坏的）时也要往下走，
     * 不能直接 return —— 那会停在「内置」，用户看到的就是"默认音效变内置了"。 */
    if (load_cur_name(nm, 28) && nm[0]) {
        for (i = 0; i < g_sfx_cnt; i++)
            if (same_name(g_sfx_name[i], nm)) { sfx_switch(i + 1u); return; }
    }
    sfx_switch(0u);   /* 默认=内置（苹果音效）；要选 SD 文件可由 sfx_cur 指定 */
}

static void copy_str(char *d, int cap, const char *s)
{
    int k = 0;
    while (*s && k < cap - 1) d[k++] = *s++;
    d[k] = 0;
}


static int item_cur(int row);
static const char *item_val_name(int row, int k);

/* 行文本一律从「真实状态」取，不能用 g_val[]：
 * g_val 只在 do_set/refresh_row 的 MGR 分支里更新，而 ITEMS[].proc 全是 0，
 * 那两个分支永不执行 —— 用 g_val 会永远显示初值（开/低/内置）。 */
static void row_text(int i)
{
    int vi;
    if (i >= NITEMS) {
        copy_str(g_buf[i], 40, "\xE4\xB8\xBB\xE9\xA2\x98");   /* 主题 */
        copy_str(g_vbuf[i], 24, THEMES[g_theme].name);
        return;
    }
    vi = item_cur(i);
    if (vi < 0) vi = 0;
    copy_str(g_buf[i], 40, ITEMS[i].name);
    copy_str(g_vbuf[i], 24, item_val_name(i, vi));
}


/* ===== 两级菜单 =====
 * g_page=0：一级菜单，只有「电子快门」入口 + 主题
 * g_page=1：电子快门页，五个功能 + 返回 */
static volatile int g_page;

static void tile_text(int i, const char *t, const char *v)
{
    copy_str(g_buf[i], 40, t);
    copy_str(g_vbuf[i], 24, v);
    lab_set(g_tit[i], g_buf[i]);
    lab_set(g_val[i], g_vbuf[i]);
}

static void grid_paint(void)
{
    const struct m7c_theme *t = &THEMES[g_theme];
    static unsigned char nav_c[4];
    int i, q;
    /* 底行颜色 = 背景 70% + 强调色 30%，淡一档，不抢功能格 */
    for (q = 0; q < 3; q++)
        nav_c[q] = (unsigned char)((int)t->bg[q] + ((int)t->acc[q] - (int)t->bg[q]) * 3 / 10);
    nav_c[3] = 255;
    for (i = 0; i < 9; i++) {
        if (!g_tile[i] || !set_color) continue;
        /* 底三格（上一页/下一页/关闭）用主题强调色，和功能格明显区分 */
        set_color((void *)g_tile[i], t->hl);   /* 九格统一同色 */
    }
}

static void bkt_cnt_text(char *d)
{
    int q = 0;
    app_num(d, g_bkt_n);
    while (d[q]) q++;
    d[q++] = ' ';
    d[q++] = (char)0xE5; d[q++] = (char)0xBC; d[q++] = (char)0xA0;
    d[q] = 0;
}

static void page_render(void)
{
    char cb[24];
    int i;
    if (g_page == 0) {
        tile_text(0, "电子快门", item_val_name(0, g_esh_en ? 0 : 1));
        tile_text(1, "LOOK", "滤镜 >");
        bkt_cnt_text(cb);
        tile_text(2, "对焦包围", cb);
        tile_text(3, "当前音效", (g_sfx_cur == 0u) ? "内置" : g_sfx_name[g_sfx_cur - 1u]);
        tile_text(4, "音量", item_val_name(1, (int)g_vol_lv));
        tile_text(5, "主题", THEMES[g_theme].name);
    } else {
        tile_text(0, "扫描音效", ">");
        {
            int hs = rate_state(PA_RATE4K);
            tile_text(1, "4K超采", (hs == 1) ? "开" : ((hs == 0) ? "关" : "?"));
        }
        {
            int s4 = prof_state(PA_PROF4K, S_CFG0_PROF);
            tile_text(2, "1080超采", (s4 == 1) ? "开" : ((s4 == 0) ? "关" : "?"));
        }
        for (i = 3; i < 6; i++) tile_text(i, "", "");
    }
    tile_text(6, "上一页", "");
    tile_text(7, "下一页", "");
    tile_text(8, "关闭", "");
    grid_paint();
    {   /* 九宫格右下是「关闭」格，旧的返回按钮藏起来 */
        float hp[2];
        hp[0] = -2000.0f; hp[1] = 0.0f;
        if (g_backp) set_pos((void *)g_backp, hp);
        if (g_backlab) set_pos((void *)g_backlab, hp);
    }
}

static void lab_set(u32 lab, const char *t)
{
    if (lab && label_text) label_text((void *)lab, t);
}

static u32 make_label(const char *txt, float x, float y, float w, float h)
{
    u32 lab = (u32)mmap_page();
    u8 *lp;
    u32 i;
    float p[2];
    if (!lab) return 0;
    label_ctor((void *)lab);
    lp = (u8 *)lab;
    for (i = 0; i < 6; i++) *(volatile u32 *)(lp + 0x2b4 + i * 4) = LABEL_ATTR[i];
    label_font((void *)lab, LABEL_ATTR[0]);
    set_layer((void *)lab, &g_layer_id);
    p[0] = x; p[1] = y;
    set_pos((void *)lab, p);
    label_size((void *)lab, w, h);
    if (txt) label_text((void *)lab, txt);
    return lab;
}

static u32 make_panel(float x, float y, float w, float h, const unsigned char *c)
{
    u32 pn = (u32)mmap_page();
    float p[2];
    if (!pn) return 0;
    panel_ctor((void *)pn);
    set_layer((void *)pn, &g_layer_id);
    p[0] = x; p[1] = y;
    set_pos((void *)pn, p);
    set_size((void *)pn, w, h);
    set_color((void *)pn, c);
    return pn;
}

static void set_row(int i)
{
    float hp[2];
    if (i < 0 || i >= NROWS) return;
    g_cur = i;
    if (g_hl && set_pos) {
        hp[0] = HL_X;
        hp[1] = HL_Y[i];
        set_pos((void *)g_hl, hp);
    }
}

/* 读一个 proc 的当前值 —— 已废弃。
 * 原实现靠 g_get(g_mgr, proc, buf) 走 HEN 借壳读值，但 ITEMS[].proc 全是 0，
 * 调用链早已断掉。保留它会带着 g_mgr/g_get/g_getbuf 一起留在二进制里，
 * 所以整条删掉（需要时从 src/m7c_menusfx.c.menu3f.bak 恢复）。 */

static void apply_theme(void)
{
    const struct m7c_theme *t = &THEMES[g_theme];
    if (g_bg && set_color)  set_color((void *)g_bg, t->bg);
    if (g_acc && set_color) set_color((void *)g_acc, t->acc);
    if (g_hl && set_color)  set_color((void *)g_hl, t->hl);
    {   int q;
        g_subbg[0] = t->hl[0]; g_subbg[1] = t->hl[1];
        g_subbg[2] = t->hl[2]; g_subbg[3] = 255;
        for (q = 0; q < 4; q++) if (g_subrow[q] && set_color) set_color((void *)g_subrow[q], g_subbg);
        if (g_subp && set_color) set_color((void *)g_subp, g_subpanel_bg);
    }
    page_render();
    Ws("TH "); Ws(t->name); NL();
}

/* 点一行：值 +1 取模 → SET →（该项需要则 EXEC）→ 回读确认 */
/* 「当前音效」的全局项：0=内置，1..cnt=文件 */
static int cur_total(void) { return 1 + (int)g_sfx_cnt; }
static int cur_pages(void)
{
    int t = cur_total();
    return (t + SUB_PER_PAGE - 1) / SUB_PER_PAGE;
}
static const char *cur_name(int gi)
{
    if (gi == 0) return "\xE5\x86\x85\xE7\xBD\xAE";              /* 内置 */
    if (gi >= 1 && gi <= (int)g_sfx_cnt && gi <= SFX_MAX)
        return g_sfx_name[gi - 1];
    return "";
}

static int item_nval(int row)
{
    if (row == ROW_CUR) {
        int p = cur_pages();
        if (p <= 1) return cur_total();          /* 一页放得下就不显示翻页键 */
        return SUB_PER_PAGE + 1;                 /* 3 项 + 第 4 格翻页 */
    }
    if (row >= NITEMS) return 3;
    return (int)ITEMS[row].nval;
}

/* k 一律是「全局索引」（0=内置，1..N=文件），不是页内索引 */
static const char *item_val_name(int row, int k)
{
    if (row == ROW_CUR) return cur_name(k);
    if (row >= NITEMS) return (k >= 0 && k < 3) ? THEMES[k].name : "";
    if (k < 0 || k >= (int)ITEMS[row].nval) return "";
    return ITEMS[row].vals[k];
}

static int item_cur(int row)
{
    if (row == ROW_ESH) return (int)g_esh_en ? 0 : 1;
    if (row == ROW_VOL) return (int)g_vol_lv;
    if (row == ROW_CUR) {
        int c = (int)g_sfx_cur;
        if (c > SFX_MAX) c = SFX_MAX;
        return c;
    }
    if (row >= NITEMS) return g_theme;
    return 0;                    /* ROW_SCAN 只有「执行」一项；g_val 已随借壳删除 */
}

/* 显式设值（子菜单选定后调用）：SET →（需则 EXEC）→ 刷新显示 */

static void sub_hide(void)
{
    float p[2];
    int k;
    /* 原来这里是「g_sub_open < 0 就返回 + 只循环 4 行」，
     * 导致开机时子菜单列常驻、且第 5 行（「开始」）永远不隐藏。 */
    p[0] = -2000.0f; p[1] = 0.0f;
    if (g_subp) set_pos((void *)g_subp, p);
    if (g_subp4) set_pos((void *)g_subp4, p);
    for (k = 0; k < 5; k++) {
        if (g_subrow[k]) set_pos((void *)g_subrow[k], p);
        if (g_sublab[k]) set_pos((void *)g_sublab[k], p);
    }
    g_sub_open = -1;
    Ws("hide\n");
}

static void sub_show(int row)
{
    float pp[2], lp[2];
    int n = item_nval(row), cur = item_cur(row), k;
    int multi = (row == ROW_CUR && cur_pages() > 1);
    int bkt = (g_page == 0 && row == 2);
    if (bkt) { n = 5; cur = -1; multi = 0; }
    Ws("sh\n");


    /* 整列背景：高度按选项数（4 行满高，少则按实际） */
    /* 背景板：4 行用 g_subp4，5 行（对焦包围）用 g_subp。
     * **不能对已存在的面板调 setSize** —— 引擎不支持后期改尺寸，调用即崩
     * （2026-12-09 实测：点「当前音效」直接复位）。所以预建两块，按需选用。 */
    {
        float bp[2];
        float off[2];
        u32 on = (n >= 5) ? g_subp : g_subp4;
        u32 offp = (n >= 5) ? g_subp4 : g_subp;
        bp[0] = SUB_X;
        bp[1] = SUB_LY[0] - 8.0f;
        off[0] = -2000.0f; off[1] = 0.0f;
        if (on) set_pos((void *)on, bp);
        if (offp && offp != on) set_pos((void *)offp, off);
    }

    for (k = 0; k < 5; k++) {
        int gi = -1, hide = 0;
        if (k >= n) hide = 1;
        else if (multi && k < SUB_PER_PAGE) {
            gi = g_sub_page * SUB_PER_PAGE + k;
            /* 末页不足 3 项时保留空行（用户要求），不隐藏。
             * 翻页键永远固定在最后一行 k == SUB_PER_PAGE。 */
        } else if (!multi) {
            gi = k;
        }
        if (hide) {
            pp[0] = -2000.0f; pp[1] = 0.0f;
            if (g_subrow[k]) set_pos((void *)g_subrow[k], pp);
            if (g_sublab[k]) set_pos((void *)g_sublab[k], pp);
            continue;
        }
        /* 文本：当前值前面加 ">" */
        {
            char *d = g_subbuf[k];
            const char *v;
            int mark = 0, q = 0;
            if (bkt) {                                /* 对焦包围参数行 */
                d[0] = ' ';
                d[1] = ' ';
                bkt_sub_text(k, d + 2);
            } else {
                if (multi && k == SUB_PER_PAGE) {     /* 第 4 格：翻页键 */
                    v = ((g_sub_page + 1) >= cur_pages())
                        ? "\xE4\xB8\x8A\xE4\xB8\x80\xE9\xA1\xB5"
                        : "\xE4\xB8\x8B\xE4\xB8\x80\xE9\xA1\xB5";
                } else {
                    v = item_val_name(row, gi);
                    mark = (gi == cur);
                }
                d[q++] = mark ? '>' : ' ';
                d[q++] = ' ';
                while (*v && q < 22) d[q++] = *v++;
                d[q] = 0;
            }
        }
        pp[0] = SUB_X; pp[1] = SUB_LY[k];
        if (g_subrow[k]) set_pos((void *)g_subrow[k], pp);
        lp[0] = SUB_X + 13.0f; lp[1] = SUB_LY[k];   /* 文字比原来左移 5px */
        if (g_sublab[k]) {
            set_pos((void *)g_sublab[k], lp);
            if (label_text) label_text((void *)g_sublab[k], g_subbuf[k]);
        }
    }
    g_sub_open = row;
    Ws("sub="); Wdec((u32)row); Ws(" n="); Wdec((u32)n);
    Ws(" pg="); Wdec((u32)g_sub_page); NL();
}

/* 打开浮窗：先把页码定位到「当前值所在页」，免得每次都要从头翻 */
static void sub_open(int row)
{
    if (row == ROW_CUR) {
        int p = cur_pages();
        int c = item_cur(ROW_CUR);
        g_sub_page = (p > 1) ? (c / SUB_PER_PAGE) : 0;
        if (p > 0 && g_sub_page >= p) g_sub_page = p - 1;
    } else {
        g_sub_page = 0;
    }
    sub_show(row);
}

static void sub_apply(int row, int k)
{
    if (g_page == 0 && row == 2) {             /* 对焦包围参数 */
        if (k == 0)      g_bkt_n = (g_bkt_n >= 30) ? 5 : g_bkt_n + 5;
        else if (k == 1) g_bkt_step = (g_bkt_step >= 7) ? 1 : g_bkt_step + 1;
        else if (k == 2) {
            static const int W[5] = { 800, 1200, 1500, 2000, 2500 };
            int i, nx = 0;
            for (i = 0; i < 5; i++) if (W[i] == g_bkt_wait) { nx = (i + 1) % 5; break; }
            g_bkt_wait = W[nx];
        } else if (k == 3) {
            static const int D[4] = { 1000, 3000, 5000, 8000 };
            int i, nx = 0;
            for (i = 0; i < 4; i++) if (D[i] == g_bkt_delay) { nx = (i + 1) % 4; break; }
            g_bkt_delay = D[nx];
        } else {
            bkt_start();
            sub_hide();
            toggle_ui();
            return;
        }
        save_cfg();                 /* 参数落盘，重启后保留 */
        sub_hide();
        page_render();              /* 主菜单「包围 N」要跟着变 */
        sub_show(row);
        return;
    }
    /* 「当前音效」的第 4 格是翻页键：翻完重绘，不关闭浮窗 */
    if (row == ROW_CUR && cur_pages() > 1 && k == SUB_PER_PAGE) {
        int p;
        Ws("pg a\n");
        p = cur_pages();
        Ws("pg b p="); Wdec((u32)p); NL();
        if (p < 1) p = 1;
        /* 不用取模：改用加减，避免编译器生成除法（之前崩在取模那一行） */
        {
            int nx = g_sub_page + 1;
            if (nx < 0 || nx >= p) nx = 0;
            g_sub_page = nx;
        }
        Ws("pgc\n");
        /* **不要再调 sub_hide()**：sub_show 本身会把多余行移出屏。
         * 同一帧里「先把 5 行移出屏、再移回来」会让渲染线程崩
         * （2026-12-09 实测：点音效翻页键必复位，日志停在取模之后）。
         * 只重画、不隐藏，位置变化是一次性的。 */
        sub_show(row);
        Ws("pg e\n");
        return;
    }
    if (row >= NITEMS) {
        g_theme = k;
        save_cfg();
        apply_theme();
        sub_hide();
        /* 主题属于一级页的 row1，绝不能按 row(=4) 去写标签 ——
         * 否则会在第 5 行（ROW_LY[4]）位置多出一个点不动的「主题」。 */
        page_render();
        return;
    }
    if (row == ROW_CUR && cur_pages() > 1)
        do_set(row, g_sub_page * SUB_PER_PAGE + k);   /* 页内索引 -> 全局索引 */
    else
        do_set(row, k);
    sub_hide();
    page_render();   /* 宫格文字靠重绘，不能再写行标签 */
}


#define LOOK_FLAG "/tmp/jiritsu/look_open"

/* 浮层左下角的三横线按钮：写这个文件 = 请求打开音效菜单。
 * 反过来我们把「菜单是否开着」写到固定地址，浮层据此隐藏按钮。 */
#define MENU_OPEN_FLAG (*(volatile unsigned char *)0x0780DC72u)
#define MENU_REQ_FLAG  (*(volatile unsigned char *)0x0780DC73u)

static void look_request(void)
{
    long fd;
    sc3(10, (long)LOOK_FLAG, 0, 0);                 /* unlink 旧标志 */
    fd = sc3(SYS_open, (long)LOOK_FLAG, 01|0100|01000, 0644); /* W|CREAT|TRUNC */
    if (fd >= 0) { sc3(SYS_write, fd, (long)"1", 1); sc3(SYS_close, fd, 0, 0); }
}

static void toggle_ui(void);

static void on_touch(int x, int y)
{
    int row, k;


    if (g_sub_open >= 0) {                     /* 小浮窗优先 */
        int n = (g_page == 0 && g_sub_open == 2) ? 5 : item_nval(g_sub_open);
        if (x >= 419 && x <= 604) {
            if (y >= SUB_Y0) {
                k = (y - SUB_Y0) / SUB_STRIDE;
                if (k >= 0 && k < n) { sub_apply(g_sub_open, k); return; }
                sub_hide();
                return;
            }
            sub_hide();
            return;
        }
        sub_hide();
        return;
    }

    /* 九宫格命中：3 列 × 3 行，x 6..414 / y 58..428 */
    if (x < 6 || x > 414 || y < 58 || y > 428) return;
    {
        int c = (x - 6) / 138, r = (y - 58) / 126, i;
        if (c > 2) c = 2;
        if (r > 2) r = 2;
        i = r * 3 + c;
        if (i == 6) { if (g_page > 0) g_page--; page_render(); return; }
        if (i == 7) { if (g_page < 1) g_page++; page_render(); return; }
        if (i == 8) { toggle_ui(); return; }
        if (g_page == 0) {
            if (i == 0)      do_set(ROW_ESH, g_esh_en ? 1 : 0);
            else if (i == 1) { look_request(); toggle_ui(); return; }
            else if (i == 2) { sub_open(2); return; }
            else if (i == 3) { sub_open(ROW_CUR); return; }
            else if (i == 4) do_set(ROW_VOL, (int)((g_vol_lv + 1u) % 3u));
            else if (i == 5) { g_theme = (g_theme + 1) % 3; apply_theme(); save_cfg(); return; }
        } else {
            if (i == 0) do_set(ROW_SCAN, 0);
            else if (i == 1) { k4_toggle(); return; }
            else if (i == 2) { hd_toggle(); return; }
        }
        page_render();
    }
}

/* ===== 合并版：UI 构建 + 合并心跳 ===== */
static int g_built;
static volatile char g_lock;
static u32 g_visible;
static int g_last_touch_v;

static void build_ui(void)
{
    u32 i;
    static const unsigned char DARK[4] = {10, 12, 16, 255};
    static const unsigned char ACC[4]  = {234, 106, 28, 255};
    static const unsigned char HL[4]   = {44, 48, 58, 235};

    g_built = 1;
    get_inst = (void *(*)(void))g_dlsym_m((void *)0, "_ZN2ux6wgtsys12WidgetSystem15sys_getInstanceEv");
    create_layer = (void *(*)(void *, const u32 *))g_dlsym_m((void *)0, "_ZN2ux6wgtsys12WidgetSystem11createLayerERKNS_4core2IDE");
    gen_id = (u32 (*)(const char *))g_dlsym_m((void *)0, "_ZN2ux4core2ID5genIDEPKc");
    layer_active = (void (*)(void *, int))g_dlsym_m((void *)0, "_ZN2ux6wgtsys5Layer9setActiveEb");
    layer_clear = (void (*)(void *, int))g_dlsym_m((void *)0, "_ZN2ux6wgtsys5Layer8setClearEb");
    move_last = (void (*)(void *))g_dlsym_m((void *)0, "_ZN2ux6wgtsys9LayerBase8moveLastEv");
    panel_ctor = (void (*)(void *))g_dlsym_m((void *)0, "_ZN9GEN_PanelC1Ev");
    set_layer = (void (*)(void *, const u32 *))g_dlsym_m((void *)0, "_ZN2ux6wgtsys6Widget10setLayerIDERKNS_4core2IDE");
    set_pos = (void (*)(void *, const float *))g_dlsym_m((void *)0, "_ZN2ux6wgtsys6Widget11setLocalPosERKNS_4core7Vector2E");
    set_size = (void (*)(void *, float, float))g_dlsym_m((void *)0, "_ZN9GEN_Panel7setSizeEff");
    set_color = (void (*)(void *, const unsigned char *))g_dlsym_m((void *)0, "_ZN9GEN_Panel14setColorDirectERKN6stella6CColorE");
    label_ctor = (void (*)(void *))g_dlsym_m((void *)0, "_ZN9GEN_LabelC1Ev");
    label_font = (void (*)(void *, u32))g_dlsym_m((void *)0, "_ZN9GEN_Label7setFontEj");
    label_size = (void (*)(void *, float, float))g_dlsym_m((void *)0, "_ZN9GEN_Label7setSizeEff");
    label_text = (void (*)(void *, const char *))g_dlsym_m((void *)0, "_ZN9GEN_Label13setTextDirectEPKc");
    key_inst = (void *(*)(void))g_dlsym_m((void *)0, "_ZN10InfraInput11GetInstanceEv");
    key_status = (int (*)(void *, int, int, void *))g_dlsym_m((void *)0, "_ZN10InfraInput14GetEventStatusEiiP16_InfraInputEvent");
    get_layer = (void *(*)(void *, const u32 *))g_dlsym_m((void *)0, "_ZNK2ux6wgtsys12WidgetSystem8getLayerERKNS_4core2IDE");
    g_mstate = (mouse_state_fn)g_dlsym_m((void *)0, "_ZNK2ux6wgtsys12WidgetSystem13getMouseStateEhh");
    g_mpos = (mouse_pos_fn)g_dlsym_m((void *)0, "_ZNK2ux6wgtsys12WidgetSystem24getMousePosInFramebufferEhRsS2_");

    if (!get_inst || !create_layer || !gen_id || !panel_ctor || !set_layer ||
        !set_pos || !set_size || !set_color || !label_ctor || !label_font ||
        !label_size || !label_text) {
        Ws("no ui sym\n"); return;
    }
    g_system = (u32)get_inst();
    g_keys = key_inst ? (u32)key_inst() : 0;
    if (g_system < 0x10000u) { Ws("bad sys\n"); return; }

    /* MGR 借壳（g_mgr/g_get/g_set/g_exec）已整体移除：
     * ITEMS[].proc 全为 0，没有任何功能再走原生 proc，借壳成了纯负担。 */

    g_layer_id = gen_id("A7C_MSFQ");
    if (get_layer) {
        void *ex = get_layer((void *)g_system, &g_layer_id);
        if (ex) { Ws("同名层已存在，放弃\n"); return; }
    }
    g_layer = (u32)create_layer((void *)g_system, &g_layer_id);
    if (g_layer < 0x10000u) { Ws("建层失败\n"); return; }
    if (layer_clear) layer_clear((void *)g_layer, 0);
    if (layer_active) layer_active((void *)g_layer, 0);

    g_bg = make_panel(0.0f, 0.0f, BG_W, BG_H, DARK);
    make_label("我的菜单", -86.0f, 12.0f, 340.0f, 40.0f);
    g_tile[0] = make_panel(6.0f, 58.0f, 132.0f, 118.0f, (0 >= 6) ? DARK : HL);
    g_tile[1] = make_panel(144.0f, 58.0f, 132.0f, 118.0f, (1 >= 6) ? DARK : HL);
    g_tile[2] = make_panel(282.0f, 58.0f, 132.0f, 118.0f, (2 >= 6) ? DARK : HL);
    g_tile[3] = make_panel(6.0f, 184.0f, 132.0f, 118.0f, (3 >= 6) ? DARK : HL);
    g_tile[4] = make_panel(144.0f, 184.0f, 132.0f, 118.0f, (4 >= 6) ? DARK : HL);
    g_tile[5] = make_panel(282.0f, 184.0f, 132.0f, 118.0f, (5 >= 6) ? DARK : HL);
    g_tile[6] = make_panel(6.0f, 310.0f, 132.0f, 59.0f, (6 >= 6) ? DARK : HL);   /* 底行高度减半 */
    g_tile[7] = make_panel(144.0f, 310.0f, 132.0f, 59.0f, (7 >= 6) ? DARK : HL);   /* 底行高度减半 */
    g_tile[8] = make_panel(282.0f, 310.0f, 132.0f, 59.0f, (8 >= 6) ? DARK : HL);   /* 底行高度减半 */
    g_tit[0] = make_label("--------------", 14.0f, 68.0f, 116.0f, 40.0f);
    g_val[0] = make_label("--------------", 14.0f, 120.0f, 116.0f, 40.0f);
    g_tit[1] = make_label("--------------", 152.0f, 68.0f, 116.0f, 40.0f);
    g_val[1] = make_label("--------------", 152.0f, 120.0f, 116.0f, 40.0f);
    g_tit[2] = make_label("--------------", 290.0f, 68.0f, 116.0f, 40.0f);
    g_val[2] = make_label("--------------", 290.0f, 120.0f, 116.0f, 40.0f);
    g_tit[3] = make_label("--------------", 14.0f, 194.0f, 116.0f, 40.0f);
    g_val[3] = make_label("--------------", 14.0f, 246.0f, 116.0f, 40.0f);
    g_tit[4] = make_label("--------------", 152.0f, 194.0f, 116.0f, 40.0f);
    g_val[4] = make_label("--------------", 152.0f, 246.0f, 116.0f, 40.0f);
    g_tit[5] = make_label("--------------", 290.0f, 194.0f, 116.0f, 40.0f);
    g_val[5] = make_label("--------------", 290.0f, 246.0f, 116.0f, 40.0f);
    g_tit[6] = make_label("--------------", 14.0f, 320.0f, 116.0f, 40.0f);
    g_val[6] = make_label("--------------", 14.0f, 372.0f, 116.0f, 40.0f);
    g_tit[7] = make_label("--------------", 152.0f, 320.0f, 116.0f, 40.0f);
    g_val[7] = make_label("--------------", 152.0f, 372.0f, 116.0f, 40.0f);
    g_tit[8] = make_label("--------------", 290.0f, 320.0f, 116.0f, 40.0f);
    g_val[8] = make_label("--------------", 290.0f, 372.0f, 116.0f, 40.0f);
    if (move_last) move_last((void *)g_layer);
    g_subp = make_panel(-2000.0f, 0.0f, SUB_W, 268.0f, g_subpanel_bg);
    g_subp4 = make_panel(-2000.0f, 0.0f, SUB_W, 4.0f * (float)SUB_STRIDE + 12.0f,
                         g_subpanel_bg);
    for (i = 0; i < 5; i++) {
        g_subrow[i] = make_panel(-2000.0f, 0.0f, SUB_W, 44.0f, g_subbg);
        g_sublab[i] = make_label("--------------", -2000.0f, 0.0f, 162.0f, 40.0f);
    }
    g_backp = make_panel(BACK_X, BACK_Y, BACK_W, BACK_H, g_subbg);
    g_backlab = make_label("\xE8\xBF\x94\xE5\x9B\x9E", BACK_X + 18.0f, BACK_Y + 6.0f, 60.0f, 32.0f);
    page_render();
    sub_hide();          /* 初始状态：子菜单列必须藏起来（否则「开始」那行常驻） */
    Ws("ui r="); Wdec(NROWS); Ws("\n");
}

static void toggle_ui(void)
{
    if (SFX_ONLY) { g_visible = 0u; MENU_OPEN_FLAG = 0u; return; }
    g_visible = !g_visible;
    MENU_OPEN_FLAG = g_visible ? 1u : 0u;
    if (layer_active) layer_active((void *)g_layer, (int)g_visible);
    if (g_visible && move_last) move_last((void *)g_layer);
    Ws("toggle -> "); Wdec(g_visible); NL();
    if (g_visible) { g_page = 0; set_row(0); page_render(); }
    else { sub_hide(); g_page = 0; }
}

static int sfx_should_reload(void)
{
    long f = sc3(SYS_open, (long)"/tmp/jiritsu/sfx_reload", 0, 0);
    if (f >= 0) { sc3(SYS_close, f, 0, 0); sc3(SYS_unlink, (long)"/tmp/jiritsu/sfx_reload", 0, 0); return 1; }
    return 0;
}

static int sfx_should_stop(void)
{
    long f = sc3(SYS_open, (long)"/tmp/jiritsu/sfx_stop", 0, 0);
    if (f >= 0) { sc3(SYS_close, f, 0, 0); return 1; }
    return 0;
}

static void sfx_unhook(void)
{
    if (g_slot && g_shot_real) {
        if (sc3(SYS_mprotect, (long)(g_slot & ~0xFFFu), 0x1000, 3) == 0)
            *(volatile u32 *)g_slot = (u32)g_shot_real;
    }
    g_pending = 0;
}

/* ===== 一次性内存探针（调试用）=====
 * 目的：验证上游 ScreenCal 的钩子位移。它的钩子记录 ref=0x0659A0DA、期望字节
 * 0a0600002046fff799ff。这里把 libObj 里 ref-8..ref+8 的字节打出来，
 * 看哪个候选地址（0x5A48 / 0x5A4C 位移）真的对上。
 * 写 /tmp/jiritsu/probe.txt，只在存在 /tmp/jiritsu/probe_go 时执行一次。*/
/* ===== 一次性 VA 探针（只读，安全）=====
 * 目的：验证 2026-12-10 文档里筛出的三个候选 LUT 斜坡 VA
 *   0x6464396C / 0x64650EA2 / 0x646512A2
 * 做法：先解析 /proc/self/maps 确认该 VA 在已映射段内，再读 66 字节。
 * 未映射则跳过（绝不硬读，避免踩空把相机带复位）。
 * 触发：存在 /tmp/jiritsu/va_go */
/* ===== maps 导出（只读，安全）=====
 * 把本进程 /proc/self/maps 原样写到 /tmp/jiritsu/maps.txt，供离线推算 VA。
 * 触发：存在 /tmp/jiritsu/maps_go */
static void lp_memset_(void *d, int c, unsigned n) { unsigned char *p = (unsigned char *)d; while (n--) *p++ = (unsigned char)c; }

/* ===== 面板色彩试验（A7C 原生 API）=====
 * 依据：libBizFw.so
 *   VdfCh::VdfCh(u16 ch)                              @0x37321
 *   VdfCh::setPanelColor(const VDF_PRM_DISP_SET_PANEL_COLOR&) @0x379ED
 *   -> 组 12 字节消息 {0x2001,0x104,12,1} + prm.u8[8] + prm.u8[9]
 * 触发：/tmp/jiritsu/sc_set 内容 "a,b"（十进制 0..255）；变化时执行一次
 * 安全：先用原生调用点的 (3,7) 试；结果写 /tmp/jiritsu/sc_log
 */
static void sc_try(void)
{
    typedef void (*vdfch_ctor_fn)(void *self, unsigned short ch);
    typedef int  (*set_color_fn)(void *self, const void *prm);
    static u8 inst41[64] __attribute__((aligned(16)));
    static u8 inst42[64] __attribute__((aligned(16)));
    static u8 prm[16] __attribute__((aligned(16)));
    static int built;
    static int last_a = -1, last_b = -1, last_ch = -1;
    char buf[64];
    long fd, n;
    int a = -1, b = -1, i, k, rc, ch = 0, seen = 0;

    fd = sc3(SYS_open, (long)"/tmp/jiritsu/sc_set", 0, 0);
    if (fd < 0) return;
    n = sc3(SYS_read, fd, (long)buf, 63);
    sc3(SYS_close, fd, 0, 0);
    if (n <= 0) return;
    buf[n] = 0;
    for (i = 0, k = 0; i < n && k < 3; i++) {
        if (buf[i] >= '0' && buf[i] <= '9') {
            int v = 0;
            while (i < n && buf[i] >= '0' && buf[i] <= '9' && v < 1000) { v = v * 10 + (buf[i] - '0'); i++; }
            if (k == 0) a = v; else if (k == 1) b = v; else ch = v;
            k++; seen = k;
        }
    }
    if (a < 0 || b < 0) return;
    if (seen < 3) ch = 0x2a;
    if (a == last_a && b == last_b && ch == last_ch) return;
    last_a = a; last_b = b; last_ch = ch;

    if (!g_dlsym_m) return;
    if (!built) {
        vdfch_ctor_fn ctor = (vdfch_ctor_fn)g_dlsym_m((void *)0, "_ZN17OBJAVBBCBASECLASS5VdfChC1Et");
        if (!ctor) return;
        lp_memset_(inst41, 0, sizeof(inst41));
        lp_memset_(inst42, 0, sizeof(inst42));
        lp_memset_(prm, 0, sizeof(prm));
        ctor(inst41, 0x29u);
        ctor(inst42, 0x2au);
        built = 1;
        Ws("vdfch built (41/42)\n");
    }
    {
        set_color_fn sc = (set_color_fn)g_dlsym_m((void *)0,
            "_ZN17OBJAVBBCBASECLASS5VdfCh13setPanelColorERKN3VDF28VDF_PRM_DISP_SET_PANEL_COLORE");
        if (!sc) return;
        prm[8] = (u8)a;
        prm[9] = (u8)b;
        rc = sc((ch == 0x29) ? (void *)inst41 : (void *)inst42, prm);
    }
    {
        static const char H[] = "0123456789abcdef";
        int m = 0;
        u32 v = (u32)rc;
        int sh;
        for (sh = 28; sh >= 0; sh -= 4) buf[m++] = H[(v >> sh) & 0xfu];
        buf[m++] = '\n';
        k = (int)sc3(SYS_open, (long)"/tmp/jiritsu/sc_log", 0x241, 0644);
        if (k >= 0) { sc3(SYS_write, k, (long)buf, m); sc3(SYS_close, k, 0, 0); }
        Ws("sc rc="); Wdec((u32)(rc & 0xffffu)); NL();
    }
}

/* ===== 面板色闭环验证（set -> get 对照表）=====
 * 触发：存在 /tmp/jiritsu/sc_sweep
 * 输出：/tmp/jiritsu/sc_table  每行 "ch,a,b -> r8,r9"
 * 目的：不靠肉眼，用读回值判断哪一档写入被固件接受。
 */
static void sc_sweep(void)
{
    typedef void (*vdfch_ctor_fn)(void *self, unsigned short ch);
    typedef int  (*set_color_fn)(void *self, const void *prm);
    typedef int  (*get_color_fn)(void *self, void *comp);
    static u8 i41[64] __attribute__((aligned(16)));
    static u8 i42[64] __attribute__((aligned(16)));
    static u8 prm[16] __attribute__((aligned(16)));
    static u8 comp[64] __attribute__((aligned(16)));
    static const u8 cand[][2] = { {0,0},{0,3},{0,7},{3,0},{3,3},{3,7},{7,0},{7,7},{7,15} };
    static int done;
    vdfch_ctor_fn ctor;
    set_color_fn setf;
    get_color_fn getf;
    char out[700];
    int n = 0, k, i, rc;
    long fd;

    if (done) return;
    if (sc3(SYS_open, (long)"/tmp/jiritsu/sc_sweep", 0, 0) < 0) return;
    done = 1;
    if (!g_dlsym_m) return;
    ctor = (vdfch_ctor_fn)g_dlsym_m((void *)0, "_ZN17OBJAVBBCBASECLASS5VdfChC1Et");
    setf = (set_color_fn)g_dlsym_m((void *)0,
        "_ZN17OBJAVBBCBASECLASS5VdfCh13setPanelColorERKN3VDF28VDF_PRM_DISP_SET_PANEL_COLORE");
    getf = (get_color_fn)g_dlsym_m((void *)0,
        "_ZN17OBJAVBBCBASECLASS5VdfCh13getPanelColorERN3VDF33VDF_PRM_DISP_GET_PANEL_COLOR_COMPE");
    if (!ctor || !setf || !getf) { Ws("sweep: sym missing\n"); return; }
    lp_memset_(i41, 0, sizeof(i41));
    lp_memset_(i42, 0, sizeof(i42));
    ctor(i41, 0x29u);
    ctor(i42, 0x2au);

    for (k = 0; k < 2; k++) {
        void *inst = k ? (void *)i42 : (void *)i41;
        int ch = k ? 0x2a : 0x29;
        for (i = 0; i < (int)(sizeof(cand)/2); i++) {
            lp_memset_(prm, 0, sizeof(prm));
            lp_memset_(comp, 0, sizeof(comp));
            prm[8] = cand[i][0];
            prm[9] = cand[i][1];
            rc = setf(inst, prm);
            getf(inst, comp);
            /* ch,a,b -> rc r8 r9 */
            out[n++] = (char)('0' + (ch / 10) % 10);
            out[n++] = (char)('0' + ch % 10);
            out[n++] = ',';
            out[n++] = (char)('0' + cand[i][0] / 10);
            out[n++] = (char)('0' + cand[i][0] % 10);
            out[n++] = ',';
            out[n++] = (char)('0' + cand[i][1] / 10);
            out[n++] = (char)('0' + cand[i][1] % 10);
            out[n++] = ' ';
            out[n++] = '-'; out[n++] = '>';
            out[n++] = ' ';
            out[n++] = (char)('0' + (rc ? 1 : 0));
            out[n++] = ' ';
            out[n++] = (char)('0' + (comp[8] / 10) % 10);
            out[n++] = (char)('0' + comp[8] % 10);
            out[n++] = ',';
            out[n++] = (char)('0' + (comp[9] / 10) % 10);
            out[n++] = (char)('0' + comp[9] % 10);
            out[n++] = '\n';
            if (n > 640) break;
        }
    }
    fd = sc3(SYS_open, (long)"/tmp/jiritsu/sc_table", 0x241, 0644);
    if (fd >= 0) { sc3(SYS_write, fd, (long)out, n); sc3(SYS_close, fd, 0, 0); }
    Ws("sweep done\n");
}

/* ===== 对焦包围执行器（从 look203.c 移植，纯 tick 驱动、不依赖 USB）=====
 * 参数文件 /tmp/jiritsu/bkt： "N,L,shotMs,settleMs[,delayMs]"（读完即 unlink）
 * 流程：S2按下 -> 80ms -> S2抬起 -> shotMs -> 对焦按下 -> 80ms -> 对焦抬起
 *      -> settleMs -> 下一张。日志 /tmp/jiritsu/bkt.log（shot n/N、END）。
 * 硬前提：必须 MF、必须拔线、菜单必须关（菜单开着相机不吃快门/对焦事件）。*/
#define QID_MAIN    0x007a0020u
#define GOT_VALLOC_ 0x013d4df0u
#define GOT_SND_    0x013d5554u
#define BKT_FILE    "/tmp/jiritsu/bkt"
#define BKT_LOG     "/tmp/jiritsu/bkt.log"

static volatile int g_bkt_on;
static volatile u32 g_bkt_lock;
static int g_bkt_total, g_bkt_n, g_bkt_step, g_bkt_phase;
static u32 g_bkt_shot_ms, g_bkt_settle_ms, g_bkt_t;

static int s_len(const char *p) { int n = 0; while (p[n]) n++; return n; }

static void bkt_log2(const char *tag, int a, int b)
{
    char buf[48];
    int n = 0, k;
    long fd;
    for (k = 0; tag[k] && n < 10; k++) buf[n++] = tag[k];
    buf[n++] = ' ';
    app_num(buf + n, a); n += s_len(buf + n);
    buf[n++] = ' ';
    app_num(buf + n, b); n += s_len(buf + n);
    buf[n++] = '\n';
    fd = sc3(SYS_open, (long)BKT_LOG, 0x441, 0644);
    if (fd >= 0) { sc3(SYS_write, fd, (long)buf, n); sc3(SYS_close, fd, 0, 0); }
}

static int bkt_key(u32 key, u32 st, u32 ex)
{
    int (*valloc)(u32, void **, u32, u32);
    int (*snd)(u32, void *);
    void *msg = 0;
    int rc;
    if (!g_obj) return -1;
    valloc = *(int (**)(u32, void **, u32, u32))(unsigned)(g_obj + GOT_VALLOC_);
    snd = *(int (**)(u32, void *))(unsigned)(g_obj + GOT_SND_);
    if (!valloc || !snd) return -2;
    rc = valloc(QID_MAIN, &msg, 16u, 1u);
    if (rc != 0 || !msg) return -3;
    ((u32 *)msg)[0] = key;
    ((u32 *)msg)[1] = 0u;
    ((u32 *)msg)[2] = st;
    ((u32 *)msg)[3] = ex;
    __asm__ volatile("dsb" ::: "memory");
    return snd(QID_MAIN, msg);
}

static int bkt_parse(const char *s)
{
    int v[5] = { 0, 0, 0, 0, 0 };
    int k = 0;
    while (*s && k < 5) {
        int x = 0, got = 0;
        while (*s >= '0' && *s <= '9') { x = x * 10 + (*s - '0'); s++; got = 1; }
        if (!got) break;
        v[k++] = x;
        if (*s == ',') s++;
    }
    if (k < 4) return 0;
    if (v[0] < 1 || v[0] > 40) return 0;
    if (v[1] < 1 || v[1] > 7) return 0;
    g_bkt_total = v[0];
    g_bkt_step = v[1];
    g_bkt_shot_ms = (u32)(v[2] < 200 ? 200 : v[2]);
    g_bkt_settle_ms = (u32)(v[3] < 100 ? 100 : v[3]);
    g_bkt_t = now_ms2() + ((k >= 5 && v[4] > 0) ? (u32)v[4] : 3000u);
    return 1;
}

/* ===== 对焦包围执行器（线程版）=====
 * 2026-12-13 01:10 事故：原实现从主线程信号量钩子里调 snd(QID_MAIN)（同步等主队列）
 *   → 等自己 → 主线程死锁 → 关机键失效，只能拔电池。
 * 修法：把"按快门/推对焦"这类会阻塞的调用放到**独立线程**里，
 *   主线程（钩子）只负责"看参数文件 + 置标志"，永不阻塞。
 */
static void bkt_step(void)   /* 只在 worker 线程里跑 */
{
    u32 now = now_ms2();
    if ((int)(now - g_bkt_t) < 0) return;
    switch (g_bkt_phase) {
    case 0:
        bkt_key(0x1A00000Eu, 1u, 0u);
        g_bkt_t = now + 80u;
        g_bkt_phase = 1;
        break;
    case 1:
        bkt_key(0x1A00000Eu, 0u, 0u);
        g_bkt_n++;
        bkt_log2("shot", g_bkt_n, g_bkt_total);
        if (g_bkt_n >= g_bkt_total) {
            __atomic_store_n(&g_bkt_on, 0u, __ATOMIC_RELEASE);
            bkt_log2("END", g_bkt_n, 0);
            break;
        }
        g_bkt_phase = 2;
        g_bkt_t = now + g_bkt_shot_ms;
        break;
    case 2:
        bkt_key(0x1A000025u, 1u, (u32)g_bkt_step);
        g_bkt_t = now + 80u;
        g_bkt_phase = 3;
        break;
    case 3:
        bkt_key(0x1A000025u, 0u, (u32)g_bkt_step);
        g_bkt_phase = 0;
        g_bkt_t = now + g_bkt_settle_ms;
        break;
    default:
        __atomic_store_n(&g_bkt_on, 0u, __ATOMIC_RELEASE);
        break;
    }
}

static void *bkt_worker(void *arg)
{
    typedef unsigned (*usleep_fn_t)(unsigned);
    usleep_fn_t us = (usleep_fn_t)g_dlsym_m((void *)0, "usleep");
    (void)arg;
    for (;;) {
        if (__atomic_load_n(&g_bkt_on, __ATOMIC_ACQUIRE)) bkt_step();
        if (us) us(8000u);
    }
    return (void *)0;
}

static void bkt_start_worker(void)
{
    typedef int (*pc_fn_t)(void *, const void *, void *(*)(void *), void *);
    static int started;
    pc_fn_t pc;
    if (started) return;
    if (!g_dlsym_m) return;
    pc = (pc_fn_t)g_dlsym_m((void *)0, "pthread_create");
    if (!pc) { Ws("no pthread_create\n"); return; }
    started = 1;
    if (pc((void *)0, (const void *)0, bkt_worker, (void *)0) != 0) {
        Ws("pthread_create fail\n");
        started = 0;
    } else {
        Ws("bkt worker up\n");
    }
}

/* 2026-12-13 01:34 二次事故：线程版仍崩（pthread_create 在本 payload 环境不可靠）。
 * 在找到可靠的异步按键注入方式之前，这里强制禁用：参数照收、只写日志、绝不执行。*/
#define BKT_DISABLED 1

/* 主线程（钩子）里只做这件事：看参数文件、置标志。绝不发消息、绝不等待。 */
static void bkt_poll(void)
{
    char buf[32];
    long fd, n;
#if BKT_DISABLED
    fd = sc3(SYS_open, (long)BKT_FILE, 0, 0);
    if (fd < 0) return;
    n = sc3(SYS_read, fd, (long)buf, 31);
    sc3(SYS_close, fd, 0, 0);
    if (n <= 0) return;
    sc3(SYS_unlink, (long)BKT_FILE, 0, 0);
    bkt_log2("DISABLED", (int)n, 0);
    return;
#endif
    if (__atomic_load_n(&g_bkt_on, __ATOMIC_ACQUIRE)) return;
    fd = sc3(SYS_open, (long)BKT_FILE, 0, 0);
    if (fd < 0) return;
    n = sc3(SYS_read, fd, (long)buf, 31);
    sc3(SYS_close, fd, 0, 0);
    if (n <= 0) return;
    sc3(SYS_unlink, (long)BKT_FILE, 0, 0);
    buf[n] = 0;
    if (!bkt_parse(buf)) { bkt_log2("badparam", (int)n, 0); return; }
    g_bkt_n = 0;
    g_bkt_phase = 0;
    g_bkt_t = now_ms2();
    bkt_start_worker();
    __atomic_store_n(&g_bkt_on, 1u, __ATOMIC_RELEASE);
    bkt_log2("start", g_bkt_total, g_bkt_step);
}

static void bkt_tick(u32 n)
{
    if (g_bkt_on) { if ((n & 15u) != 0u) return; }
    else if ((n & 255u) != 0u) return;
    if (__atomic_test_and_set(&g_bkt_lock, __ATOMIC_ACQ_REL)) return;
    bkt_poll();
    __atomic_clear(&g_bkt_lock, __ATOMIC_RELEASE);
}

static int my_sem(void *a, void *b, void *c, void *d)
{
    if (!g_dead && sfx_should_stop()) { g_dead = 1u; sfx_unhook(); }
    if (!g_dead && sfx_should_reload()) restore_cur();
    if (g_dead) return g_sem_orig ? g_sem_orig(a, b, c, d) : 0;

    u32 n = ++g_ticks;
    bkt_tick(n);
    if ((n & 63u) == 0u) { sc_try(); sc_sweep(); }

    /* ---------- 音频：播放（钩子置的 pending） ---------- */
    if (g_pending) {
        u32 t;
        if (__atomic_exchange_n(&g_pending, 0u, __ATOMIC_ACQ_REL)) {
            t = now_ms2();
            if (g_ss_inst && (!g_last_play_ms || (t - g_last_play_ms) >= DEDUPE_MS)) {
                g_last_play_ms = t;
                play_ss();
                g_plays_fired++;
                m7c_sfx_state[8] = (u32)g_plays_fired;
                m7c_sfx_state[9] = t;
            } else {
                m7c_sfx_state[10] = m7c_sfx_state[10] + 1;
            }
        }
    }

    /* ---------- 音频：SD 探测（首次） ---------- */
    if (!g_sd_done && F_FindFirst) {
        if (g_sd_probe < 15u && (n & 127u) == 0u) {
            sfx_scan();                       /* 自动扫描，免手动 */
            g_sd_probe++;
            if (g_sfx_cnt) {
                g_sd_done = 1u;
                restore_cur();                /* 恢复上次选中 */
            }
        } else if (g_sd_probe >= 15u) {
            g_sd_done = 1u;
        }
    } else if (!g_sd_done) {
        g_sd_done = 1u;
    }

    /* ---------- 外部菜单改动：音量热同步（sfx_cfg[1]）---------- */
    if (g_sd_done && (n & 511u) == 0u) { ext_vol_sync(); burst_cfg(); }

    /* ---------- 音频：注入 kind16 ---------- */
    if (g_sd_done && !g_retagged && g_adf_len && (n & 255u) == 0u) {
        if (inject_kind16() == 0) g_retagged = 1u;
    }

    /* ---------- 菜单：建 UI（线程门禁 + 原子锁） ---------- */
    if (!g_built && n > 2) {
        if (!__atomic_test_and_set(&g_lock, __ATOMIC_ACQ_REL)) {
            u32 tid = (u32)sc3(SYS_gettid, 0, 0, 0);
            if (comm_is(tid, "I-InputRepeat") || comm_is(tid, "grm_dn") || comm_is(tid, "im.elf"))
                build_ui();
            else
                __atomic_clear(&g_lock, __ATOMIC_RELEASE);
        }
    } else if (g_built) {
        /* 长按 MENU：两级采样。
         * 外层 (n & 15) 粗筛 —— 绝不能每个 tick 都进来：my_sem 是信号量钩子的
         * 替代品，调用频率极高，原来每 64 tick 才做一次 syscall，改成每 tick
         * 会让 clock_gettime 频率涨 64 倍，直接把关键路径拖垮（实测会整机复位）。
         * 内层再用 40ms 时间戳精判，保证判定精度不再随 tick 频率漂移。 */
        if ((n & 15u) == 0) {
            static u32 hold_from;
            static int hold_done;
            static u32 last_key_ms;
            u32 t = now_ms2();
            if (!last_key_ms || (u32)(t - last_key_ms) >= 40u) {
                int st;
                static int st_odd;             /* 只打印一次非 0/1 的状态值 */
                last_key_ms = t;
                st = key_status ? key_status((void *)g_keys, 2, (int)MENU_EVENT, 0) : -1;
                if (st != 0 && st != 1 && !st_odd) {
                    st_odd = 1;
                    Ws("st 异常值="); Wint(st); NL();
                }
                if (st == 1) {
                    if (!hold_from) hold_from = t;
                    else if (!hold_done && (u32)(t - hold_from) >= HOLD_MS) {
                        hold_done = 1;         /* 一次长按只触发一次，松手才复位 */
                        toggle_ui();
                    }
                } else if (st == 0) {
                    hold_from = 0;
                    hold_done = 0;
                } else if (hold_from && (u32)(t - hold_from) > 3000u) {
                    /* 只在明确的「松开」状态复位。之前写成「任何非 1 都复位」，
                     * 结果按键中途出现中间值时计时被反复打断，表现成
                     * 「必须松手才响应」。这里对未知状态只做 3 秒看门狗兜底。 */
                    hold_from = 0;
                    hold_done = 0;
                }
            }
        }
        /* 触摸保持 64 tick 一次（频率与原来一致，避免调用量暴涨） */
        if ((n & 63u) == 0 && g_mstate && g_system && g_visible) {
            int ms = g_mstate((const void *)g_system, 0, 0);
            int prev = __atomic_exchange_n(&g_last_touch_v, ms, __ATOMIC_ACQ_REL);
            if (ms == 5 && prev != 5) {
                short x = 0, y = 0;
                if (g_mpos) g_mpos((const void *)g_system, 0, &x, &y);
                if (x == 32767 || y == 32767) {
                } else {
                    on_touch((int)x, (int)y);
                }
            } else if (ms != 0) {
                static int lastms;
                if (lastms != ms) { lastms = ms; Ws("MS="); Wdec((u32)ms); NL(); }
            }
        }
        /* 左下角按钮的请求：读固定地址，不做文件 I/O（渲染线程里 open 会卡死） */
        if ((n & 63u) == 0 && MENU_REQ_FLAG) {
            MENU_REQ_FLAG = 0u;
            if (!g_visible) toggle_ui();
        }
        /* 心跳：崩溃取证用（这条是唯一还能证明主循环活着的日志） */
        if ((n & 1023u) == 0) {
            Ws("hb n="); Wdec(n); Ws(" vis="); Wdec((u32)g_visible);
        }
    }

    return g_sem_orig ? g_sem_orig(a, b, c, d) : -1;
}

static u32 now_ms2(void)
{
    long ts[2];
    if (sc3(SYS_clock_gettime, 1, (long)ts, 0) != 0) return 0;
    return (u32)((u32)ts[0] * 1000u + (u32)ts[1] / 1000000u);
}

/* 符号解析：先 dlsym，失败用 A7C 偏移兜底 */
static u32 resolve(dlsym_fn ds, const char *name, u32 off)
{
    u32 a = 0;
    if (ds) a = (u32)ds((void *)0, name);
    if (a) return a;
    if (g_biz && off) return g_biz + off;
    return 0;
}

/* ---- 内置测试音 ---- */
static unsigned gen_click(unsigned char *out, unsigned cap)
{
    static short pcm[CLICK_N];
    unsigned i, b;
    unsigned seed = 0x12345u;
    unsigned blk;
    const unsigned n = CLICK_N;

    for (i = 0; i < n; i++) {
        int noise, amp, v;
        seed = seed * 1103515245u + 12345u;
        noise = (int)((seed >> 16) & 0x7ff) - 0x400;
        amp = (int)(n - i);
        v = (noise * amp) / (int)n;
        if (i < 60u) v = (int)((seed >> 20) & 0x7ff) - 0x400;
        pcm[i] = (short)v;
    }

    blk = (n + 30u) / 31u;
    if ((blk << 5) > cap) blk = cap >> 5;
    memzero(out, blk << 5);

    for (b = 0; b < blk; b++) {
        unsigned char *dst = out + (b << 5);
        int peak = 0;
        unsigned lo = 0;
        for (i = 0; i < 31u; i++) {
            unsigned idx = b * 31u + i;
            int v = (idx < n) ? pcm[idx] : 0;
            int a = v < 0 ? -v : v;
            if (a > peak) peak = a;
        }
        while (lo < 8u && peak > (127 << lo)) lo++;
        dst[0] = (unsigned char)lo;
        for (i = 0; i < 31u; i++) {
            unsigned idx = b * 31u + i;
            int v = (idx < n) ? pcm[idx] : 0;
            int q = (lo > 0) ? ((v >= 0) ? ((v + (1 << (lo - 1))) >> lo)
                                        : ((v - (1 << (lo - 1))) >> lo)) : v;
            if (q > 127) q = 127;
            if (q < -127) q = -127;
            dst[1u + i] = (unsigned char)(signed char)q;
        }
    }
    return blk << 5;
}

/* 只从 SD 卡读；失败返回 0 */
static unsigned rd_sd_adf(unsigned char *dst, unsigned cap)
{
    u32 h = 0;
    int rc, total = 0;
    if (!F_Open) return 0;
    rc = F_Open(SFX_DFLT[g_sfx_drv], &h, 1u);
    if (rc != 0 || !h) return 0;
    while (total < (int)cap) {
        int r = F_Read(h, dst + total, (int)(cap - total));
        if (r <= 0) break;
        total += r;
    }
    F_Close(h);
    return (total >= 64) ? (unsigned)total : 0;
}

/* 只从内置 long.adf 读；失败返回 0 */
static unsigned rd_local_adf(unsigned char *dst, unsigned cap)
{
    long f, n, total = 0;
    f = sc3(SYS_open, (long)"/tmp/jiritsu/long.adf", 0, 0);
    if (f < 0) return 0;
    while (total < (long)cap) {
        n = sc3(3, f, (long)(dst + total), (long)(cap - total));
        if (n <= 0) break;
        total += n;
    }
    sc3(SYS_close, f, 0, 0);
    return (total >= 64) ? (unsigned)total : 0;
}

/* 初始加载：内置优先（保证开机立即有声音），SD 由后台延迟替换 */
static unsigned load_adf(unsigned char *dst, unsigned cap)
{
    unsigned n = rd_local_adf(dst, cap);
    if (n) { Ws("adf: local\n"); return n; }
    n = rd_sd_adf(dst, cap);
    if (n) { Ws("音效(初始)来自 SD 卡\n"); return n; }
    return 0;
}

__attribute__((constructor)) static void init(void)
{
    long f;
    dlsym_fn ds = 0;
    u32 dsaddr = 0;
    /* 关键：这些结构体必须 16 字节对齐。上游用 static aligned(16)，
     * 放栈上默认只 4/8 字节对齐 → 构造不报错但播放静默失败。 */
    static unsigned char dmm_buf[0x40] __attribute__((aligned(16)));
    static unsigned char open_buf[0x20] __attribute__((aligned(16)));
    static unsigned char pmem_buf[0x30] __attribute__((aligned(16)));
    static unsigned char adf_buf[0x40] __attribute__((aligned(16)));
    static unsigned char ch_buf[0x40] __attribute__((aligned(16)));
    static struct dmm_alc_unit alc __attribute__((aligned(16)));
    unsigned char *dmm = dmm_buf, *open_resp = open_buf;
    unsigned char *pmem = pmem_buf, *adf = adf_buf, *ch = ch_buf;
    g_ch = ch_buf;
    void *va;
    unsigned clen, cap;
    int rc, p;

    f = sc3(SYS_open, (long)FLAG, 0, 0);
    if (f < 0) return;
    sc3(SYS_close, f, 0, 0);

    fd = (int)sc3(SYS_open, (long)LOGP, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) return;

    m7c_sfx_state[0] = 0x53463235u;   /* "SF25" 标记 */
    {
        u32 dladdr = 0;
        if (in_seg(g_obj + 0x013d4ba4u, 4)) {
            dladdr = *(volatile u32 *)(g_obj + 0x013d4ba4u);
            if (dladdr > 0x10000u) {
                typedef void *(*dlopen_fn)(const char *, int);
                ((dlopen_fn)dladdr)(SELF, 2);
            }
        }
    }

    parse_maps();
    if (!g_obj || !g_biz) { Ws("库缺失\n"); return; }

    /* dlsym 地址来自 libObj 的 GOT */
    if (in_seg(g_obj + 0x013d46d4u, 4)) {
        dsaddr = *(volatile u32 *)(g_obj + 0x013d46d4u);
        if (dsaddr > 0x10000u) ds = (dlsym_fn)dsaddr;
    }
    Ws("dlsym="); Whex(dsaddr); NL();
    g_dlsym_m = ds;
    load_cfg();
    if (ds) {
        F_FindFirst = (findfirst_fn)((dlsym_fn)ds)((void *)0, "Fsys_FindFirst");
        F_FindNext  = (findnext_fn)((dlsym_fn)ds)((void *)0, "Fsys_FindNext");
    }

    f_adf_ctor     = (adf_ctor_fn)resolve(ds, "_ZN17OBJAVBBCBASECLASS5AdfChC1Et", OFF_ADF_CTOR);
    f_adf_dtor     = (adf_dtor_fn)resolve(ds, "_ZN17OBJAVBBCBASECLASS5AdfChD1Ev", OFF_ADF_DTOR);
    f_adf_settable = (adf_set_table_fn)resolve(ds, "_ZN17OBJAVBBCBASECLASS5AdfCh11SysSetTableEjtjjhhh", OFF_ADF_SETTAB);
    f_adf_setpath  = (adf_set_path_fn)resolve(ds, "_ZN17OBJAVBBCBASECLASS5AdfCh10SysSetPathEh", OFF_ADF_SETPATH);
    f_adf_request  = (adf_request_fn)resolve(ds, "_ZN17OBJAVBBCBASECLASS5AdfCh10SysRequestEhhhj", OFF_ADF_REQUEST);
    f_adf_setvol   = (adf_set_vol_fn)resolve(ds, "_ZN17OBJAVBBCBASECLASS5AdfCh12SysSetVolumeEhh", OFF_ADF_SETVOL);
    f_dmm_ctor     = (dmm_ctor_fn)resolve(ds, "_ZN17OBJAVBBCBASECLASS5DmmChC1Et", OFF_DMM_CTOR);
    f_dmm_dtor     = (dmm_dtor_fn)resolve(ds, "_ZN17OBJAVBBCBASECLASS5DmmChD1Ev", OFF_DMM_DTOR);
    f_dmm_alloc    = (dmm_alloc_fn)resolve(ds, "_ZN17OBJAVBBCBASECLASS5DmmCh8allocNewEP17dmm_comp_alc_unitjtj", OFF_DMM_ALLOC);
    f_dmm_open     = (dmm_open_fn)resolve(ds, "_ZN17OBJAVBBCBASECLASS5DmmCh4openEP18dmm_comp_open_unitttj", OFF_DMM_OPEN);
    f_phyc_ctor    = (phyc_ctor_fn)resolve(ds, "_ZN12AvbbcPhycMemC1EjjNS_10CACHE_MODEEj", OFF_PHYC_CTOR);
    f_phyc_getlog  = (phyc_getlog_fn)resolve(ds, "_ZN12AvbbcPhycMem10GetLogAddrEv", OFF_PHYC_GETLOG);

    Ws("ctor="); Whex((u32)f_adf_ctor);
    Ws(" tab="); Whex((u32)f_adf_settable);
    Ws(" req="); Whex((u32)f_adf_request);
    Ws(" vol="); Whex((u32)f_adf_setvol);
    Ws(" dmm="); Whex((u32)f_dmm_alloc);
    Ws(" phyc="); Whex((u32)f_phyc_getlog); NL();

    if (!f_adf_ctor || !f_adf_settable || !f_adf_request || !f_dmm_alloc ||
        !f_dmm_open || !f_phyc_ctor || !f_phyc_getlog) {
        Ws("符号不全，放弃\n");
        return;
    }

    /* 1) 分配音频内存 */
    memzero(dmm, 0x40);
    memzero(&alc, sizeof(alc));
    f_dmm_ctor(dmm, ADF_UNIT_ID);
    rc = f_dmm_alloc(dmm, &alc, APP_UNIT_TYPE, 1u, 0u);
    Ws("ALC rc="); Wint(rc);
    Ws(" ret="); Wint((int)alc.ret_code);
    Ws(" h="); Wdec((u32)alc.unit_handle);
    Ws(" phy="); Whex(alc.phy_addr);
    Ws(" size="); Wdec(alc.size); NL();
    if (rc != 0 || alc.ret_code != 0 || alc.phy_addr == 0u || alc.size < 4096u) {
        f_dmm_dtor(dmm);
        Ws("分配失败\n");
        return;
    }

    /* 2) 打开单元 */
    memzero(open_resp, 0x20);
    rc = f_dmm_open(dmm, open_resp, alc.unit_handle, 0u, 0u);
    f_dmm_dtor(dmm);
    Ws("OPEN rc="); Wint(rc); NL();
    if (rc != 0) return;

    /* 3) 映射出可写虚拟地址 */
    memzero(pmem, 0x30);
    f_phyc_ctor(pmem, alc.phy_addr, alc.size, 1, ADF_UNIT_ID);
    va = f_phyc_getlog(pmem);
    Ws("MAP va="); Whex((u32)va); NL();
    if (!va) return;

    /* 4) 生成内置音写进去 */
    cap = (alc.size > 32768u) ? 32768u : alc.size;
    clen = load_adf((unsigned char *)va, cap);
    if (clen) {
        Ws("ENC from .adf len="); Wdec(clen); NL();
        {
            u32 i;
            for (i = 0; i < clen && i < 32768u; i++) g_adf[i] = ((unsigned char *)va)[i];
            g_adf_len = clen;
        }
    } else {
        clen = gen_click((unsigned char *)va, cap);
        Ws("ENC builtin len="); Wdec(clen); NL();
    }
    if (clen < 64u) return;

    /* 5) 注册 */
    memzero(adf, 0x40);
    f_adf_ctor(adf, ADF_UNIT_ID);
    rc = f_adf_settable(adf, APP_UNIT_TYPE, (unsigned short)alc.unit_handle, 0u, clen,
                        (unsigned char)CUSTOM_KIND_ID, 6u, 1u);
    f_adf_dtor(adf);
    
    if (rc != 0) { Ws("注册失败\n"); return; }

    /* 6) 建通道、设音量与通路 */
    memzero(ch, 0x40);
    f_adf_ctor(ch, ADF_UNIT_ID);
    rc = f_adf_setvol ? f_adf_setvol(ch, 5u, CUSTOM_KIND_ID) : -99;
    
    p = f_adf_setpath ? f_adf_setpath(ch, 3u) : -99;
    if (p != 0 && f_adf_setpath) p = f_adf_setpath(ch, 2u);
    if (p != 0 && f_adf_setpath) p = f_adf_setpath(ch, 0u);
    Ws("PATH rc="); Wint(p); NL();

    /* 7) 通道参数定好：通路 3、音量 5（上一步实测这两个组合能出声） */
    rc = f_adf_setvol ? f_adf_setvol(ch, 5u, CUSTOM_KIND_ID) : -99;
    
    rc = f_adf_setpath ? f_adf_setpath(ch, 3u) : -99;
    

    /* 8) 解析真 MakeWriteStillImage 并挂 GOT 钩子 */
    {
        dlsym_fn ds2 = 0;
        u32 dsaddr = 0, real = 0, slot;
        if (in_seg(g_obj + GOT_DLSYM, 4)) {
            dsaddr = *(volatile u32 *)(g_obj + GOT_DLSYM);
            if (dsaddr > 0x10000u) ds2 = (dlsym_fn)dsaddr;
        }
        if (ds2) real = (u32)ds2((void *)0, SYM_SHOT);
        
        if (ds2) {
            g_cat = (getid_fn)((dlsym_fn)ds2)((void *)0, SYM_CAT);
            g_mid = (getid_fn)((dlsym_fn)ds2)((void *)0, SYM_MID);
        }
        
        if (!g_cat || !g_mid) { Ws("no acc\n"); return; }
        if (real < 0x10000u) { Ws("dlsym 失败，不挂钩\n"); return; }
        g_shot_real = (shot_fn)real;

        slot = g_obj + GOT_SHOT;
        if (!in_seg(slot, 4)) { Ws("GOT 槽不在映射内\n"); return; }
        if (sc3(SYS_mprotect, (long)(slot & ~0xFFFu), 0x1000, 3) != 0) {
            Ws("mprotect fail\n");
            return;
        }
        __asm__ volatile("dsb" ::: "memory");
        *(volatile u32 *)slot = (u32)&my_send;
        __asm__ volatile("dsb" ::: "memory");
        __asm__ volatile("isb" ::: "memory");
        g_slot = slot;
    }

    m7c_sfx_state[1] = (u32)rc;
    m7c_sfx_state[2] = clen;
    m7c_sfx_state[3] = alc.phy_addr;
    m7c_sfx_state[4] = (u32)va;
    g_phy_our = alc.phy_addr;

    /* 8) 解析系统音效符号 + Fsys + 挂 osal */
    {
        dlsym_fn D = ds;
        void *inst = 0;
        int irc;
        if (D) {
            getinst_fn gi = (getinst_fn)D((void *)0, "_ZN3MWF5ObjIf11GetInstanceEPKciPPv");
            f_msg_ctor = (ctor2_fn)D((void *)0, "_ZN3MWF6ObjMsgC1Ejj");
            f_msg_dtor = (dtor1_fn)D((void *)0, "_ZN3MWF6ObjMsgD1Ev");
            f_msg_addp = (addp_fn)D((void *)0, "_ZN3MWF6ObjMsg8AddParamEjRKNS_5ParamE");
            f_prm_ctor = (pctor_fn)D((void *)0, "_ZN3MWF17ParamStd_TemplateIjLNS_5Param4TypeE8EEC1Ej");
            f_prm_dtor = (dtor1_fn)D((void *)0, "_ZN3MWF17ParamStd_TemplateIjLNS_5Param4TypeE8EED1Ev");
            f_issue    = (issue_fn)D((void *)0, "_ZN3MWF5ObjIf17IssueCommandAsyncEPvPNS_6ObjMsgE");
            F_Open  = (fsys_open_fn)D((void *)0, "Fsys_Open");
            F_Read  = (fsys_read_fn)D((void *)0, "Fsys_Read");
            F_Close = (fsys_close_fn)D((void *)0, "Fsys_Close");
            if (gi && f_msg_ctor && f_msg_addp && f_prm_ctor && f_issue) {
                irc = gi("ObjSystemSound", 0, &inst);
                
                g_ss_inst = inst;
            } else {
                Ws("no ss sym\n");
            }
        }
        /* 挂 osal 心跳 */
        {
            u32 sslot = g_obj + 0x013d4c0cu;   /* GOT_SEM */
            if (!in_seg(sslot, 4)) {
                Ws("sem slot 不在映射内\n");
            } else {
                u32 v = *(volatile u32 *)sslot;
                if (v <= 0x10000u) {
                    Ws("sem 槽值异常 "); Whex(v); NL();
                } else {
                    int mpr;
                    g_sem_orig = (sem_fn)v;
                    mpr = (int)sc3(SYS_mprotect, (long)(sslot & ~0xFFFu), 0x1000, 3);
                    if (mpr == 0) {
                        __asm__ volatile("dsb" ::: "memory");
                        *(volatile u32 *)sslot = (u32)&my_sem;
                        __asm__ volatile("dsb" ::: "memory");
                        __asm__ volatile("isb" ::: "memory");
                        Ws("sem hooked\n");
                    } else {
                    }
                }
            }
        }
    }
}
