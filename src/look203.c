/* look203_defer120.c - A7C FW 2.03 LOOK overlay（tag 120 / 远端 ver 120）—— 配合 grid bank 上限 127 的模块 *
 *
 * 相对上游 a7c-look-picker/src/look_ui.c（A7C FW 2.00）的差别：
 *   - 无 libc/libdl DT_NEEDED、无 PLT、无未定义符号
 *   - dlsym 由 688 B payload 作为 attach 的第 3 个参数传进来
 *   - syscall 走内联 SVC，小的 libc 例程本地实现
 *   - hard-float / VFPv3-D16，不用 NEON
 *
 * 三页签：滤镜 / 微调（7 项整行二分）/ 导入（SD 上的 A7Cmod/A7CLUT/*.bin）
 * Entry: int a7c_look_attach_v1(void *system, unsigned tid, void *dlsym_fn)
 */
#define A7C_LOOK_SELF_CONTAINED 1
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include "look_menu.h"

#ifndef LOOK_HOLD_MS
#define LOOK_HOLD_MS 2000u
#endif

typedef void (*ctor_fn)(void *);
typedef void (*unary_fn)(void *);
typedef void (*bool_fn)(void *, int);
typedef void (*layer_id_fn)(void *, const uint32_t *);
typedef void (*size_fn)(void *, float, float) __attribute__((pcs("aapcs")));
typedef void (*position_fn)(void *, const float *);
typedef void (*text_fn)(void *, const char *);
typedef void (*halign_fn)(void *, unsigned);
typedef void (*color_fn)(void *, const unsigned char *);
typedef uint32_t (*id_fn)(const char *);
typedef void *(*create_layer_fn)(void *, const uint32_t *);
typedef void (*mouse_position_fn)(const void *, unsigned char, short *, short *);
typedef int (*mouse_state_fn)(const void *, unsigned char, unsigned char);
/* WidgetSystem 的原生触摸投递入口（真触控用）。
 * postMouseMove(mouse, x, y, MsecTime) 先把坐标写进 this+20*mouse+0x4ac/0x4ae
 * 的缓存，再派发事件；press/release 没有坐标参数，用的就是这个缓存。 */
typedef void (*post_move_fn)(void *, unsigned char, short, short, unsigned);
typedef void (*post_btn_fn)(void *, unsigned char, unsigned char, unsigned);
typedef void (*font_fn)(void *, uint32_t);
typedef void *(*key_inst_fn)(void);
typedef int (*event_status_fn)(void *, int, int, void *);
typedef void *(*dlsym_fn)(void *, const char *);

static dlsym_fn g_dlsym;
static key_inst_fn get_instance_fn;
static event_status_fn event_status;

#define MENU_EVENT 0x150100f0

/* ------------------------------------------------------------------ */
/* inline ARM EABI syscalls                                            */
/* ------------------------------------------------------------------ */
static long sys3(unsigned nr, uint32_t a1, uint32_t a2, uint32_t a3)
{
    register uint32_t r0 __asm__("r0") = a1;
    register uint32_t r1 __asm__("r1") = a2;
    register uint32_t r2 __asm__("r2") = a3;
    register uint32_t r7 __asm__("r7") = nr;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return (long)r0;
}

static long sys4(unsigned nr, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4)
{
    register uint32_t r0 __asm__("r0") = a1;
    register uint32_t r1 __asm__("r1") = a2;
    register uint32_t r2 __asm__("r2") = a3;
    register uint32_t r3 __asm__("r3") = a4;
    register uint32_t r7 __asm__("r7") = nr;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r7) : "memory");
    return (long)r0;
}

static long sys6(unsigned nr, uint32_t a1, uint32_t a2, uint32_t a3,
                 uint32_t a4, uint32_t a5, uint32_t a6)
{
    register uint32_t r0 __asm__("r0") = a1;
    register uint32_t r1 __asm__("r1") = a2;
    register uint32_t r2 __asm__("r2") = a3;
    register uint32_t r3 __asm__("r3") = a4;
    register uint32_t r4 __asm__("r4") = a5;
    register uint32_t r5 __asm__("r5") = a6;
    register uint32_t r7 __asm__("r7") = nr;
    __asm__ volatile("svc #0" : "+r"(r0)
                     : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r7)
                     : "memory");
    return (long)r0;
}

#define SYS_write 4u
#define SYS_open 5u
#define SYS_close 6u
#define SYS_read 3u
#define SYS_unlink 10u
#define SYS_mmap 192u
#define SYS_gettid 224u
#define SYS_clock_gettime 263u
#define SYS_mprotect 125u
#define SYS_pread64 180u
#define O_WRONLY_CREAT_APPEND 0x441u
#define PROT_RW 3u
#define MAP_PRIVATE_ANON (2u | 0x20u)
#define MARK_PATH "/tmp/u.log"

/* 停止开关：注入新版本前由 PC 端写下，本实例看到后自行退场。
 * 旧实例不卸载就换库是「第一次注入必崩」的根因之一，这里给它一条体面的
 * 退出路径：停画、停 tick、把图层置为不活动，之后进程里只剩一块死内存。 */
#define STOP_PATH "/tmp/jiritsu/look_stop"

/* 每次编译换一个标签，图层 ID 随之改变，避免和旧实例撞重复 ID。 */
#ifndef LOOK_BUILD_TAG
#define LOOK_BUILD_TAG "120"
#endif
#define ID_MAIN "A7C_LOOK_PICK_V2_" LOOK_BUILD_TAG
#define ID_TICK "A7C_LOOK_PICK_TICK_V2_" LOOK_BUILD_TAG

static void dbg_mark(char c)
{
    long fd = sys3(SYS_open, (uint32_t)(uintptr_t)MARK_PATH, 0x441u, 0644u);
    if (fd < 0) return;
    sys3(SYS_write, (uint32_t)fd, (uint32_t)(uintptr_t)&c, 1u);
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
}

struct lk_timespec { uint32_t tv_sec; uint32_t tv_nsec; };

static uint32_t div_u32(uint32_t n, uint32_t d)
{
    uint32_t q = 0;
    while (n >= d) { n -= d; q++; }
    return q;
}

static uint32_t now_ms(void)
{
    struct lk_timespec t;
    t.tv_sec = 0;
    t.tv_nsec = 0;
    if (sys3(SYS_clock_gettime, 1u, (uint32_t)(uintptr_t)&t, 0u) < 0) return 0;
    return t.tv_sec * 1000u + div_u32(t.tv_nsec, 1000000u);
}

/* ------------------------------------------------------------------ */
/* freestanding libc substitutes                                       */
/* ------------------------------------------------------------------ */
static void *lk_memcpy(void *dst, const void *src, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    while (n--) *d++ = *s++;
    return dst;
}

static void *lk_memset(void *dst, int c, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    unsigned char v = (unsigned char)c;
    while (n--) *d++ = v;
    return dst;
}

static size_t lk_strlen(const char *s)
{
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

static char *lk_strcpy(char *dst, const char *src)
{
    char *d = dst;
    while ((*d++ = *src++) != 0) { }
    return dst;
}

/* Anonymous mmap gives zeroed pages.  No free() is needed for a UI that
 * lives until the camera loses power. */
static void *lk_calloc(size_t n)
{
    size_t len = (n + 3u) & ~(size_t)3u;
    long p = sys6(SYS_mmap, 0u, (uint32_t)len, PROT_RW, MAP_PRIVATE_ANON,
                  (uint32_t)-1, 0u);
    if (p < 0) return 0;
    return (void *)(uintptr_t)p;
}

/* AEABI aliases the compiler/linker may ask for. */
void __aeabi_memcpy(void *dst, const void *src, unsigned n) __attribute__((visibility("hidden")));
void __aeabi_memcpy(void *dst, const void *src, unsigned n) { lk_memcpy(dst, src, n); }
void __aeabi_memcpy4(void *dst, const void *src, unsigned n) __attribute__((visibility("hidden")));
void __aeabi_memcpy4(void *dst, const void *src, unsigned n) { lk_memcpy(dst, src, n); }
void __aeabi_memset(void *dst, unsigned n, int c) __attribute__((visibility("hidden")));
void __aeabi_memset(void *dst, unsigned n, int c) { lk_memset(dst, c, n); }
void __aeabi_memclr(void *dst, unsigned n) __attribute__((visibility("hidden")));
void __aeabi_memclr(void *dst, unsigned n) { lk_memset(dst, 0, n); }
void __aeabi_memclr4(void *dst, unsigned n) __attribute__((visibility("hidden")));
void __aeabi_memclr4(void *dst, unsigned n) { lk_memset(dst, 0, n); }

/* Minimal printf: only %d, %02d, %s, %% are used by this file. */
static unsigned put_dec(char *dst, uint32_t v, int pad2)
{
    static const uint32_t pow10[10] = {
        1000000000u, 100000000u, 10000000u, 1000000u, 100000u,
        10000u, 1000u, 100u, 10u, 1u
    };
    char tmp[12];
    unsigned n = 0, i;
    int started = 0;
    for (i = 0; i < 10; i++) {
        unsigned dig = 0;
        uint32_t p = pow10[i];
        while (v >= p) { v -= p; dig++; }
        if (dig || started || i == 9) {
            started = 1;
            tmp[n++] = (char)('0' + dig);
        }
    }
    if (pad2 && n < 2) {
        dst[0] = '0';
        if (n == 0) { dst[1] = tmp[0]; return 2; }
        dst[1] = tmp[0];
        return 2;
    }
    for (i = 0; i < n; i++) dst[i] = tmp[i];
    return n;
}

static unsigned lk_snprintf(char *dst, size_t cap, const char *fmt, ...)
{
    va_list ap;
    unsigned n = 0;
    if (!cap) return 0;
    va_start(ap, fmt);
    while (*fmt && n + 1 < cap) {
        if (*fmt != '%') { dst[n++] = *fmt++; continue; }
        fmt++;
        if (*fmt == '%') { dst[n++] = '%'; fmt++; continue; }
        int pad2 = 0;
        if (*fmt == '0') { pad2 = 1; fmt++; }
        while (*fmt >= '0' && *fmt <= '9') fmt++;
        char c = *fmt++;
        if (c == 'd') {
            int v = va_arg(ap, int);
            uint32_t u;
            if (v < 0 && n + 1 < cap) { dst[n++] = '-'; u = (uint32_t)(-(int64_t)v); }
            else u = (uint32_t)v;
            unsigned k = put_dec(&dst[n], u, pad2);
            if (n + k >= cap) k = (unsigned)(cap - n - 1);
            n += k;
        } else if (c == 'x') {          /* 无符号十六进制，诊断用 */
            uint32_t v = va_arg(ap, unsigned);
            char tmp[8];
            int k = 0;
            if (!v) tmp[k++] = '0';
            while (v && k < 8) { tmp[k++] = "0123456789abcdef"[v & 15u]; v >>= 4; }
            while (k > 0 && n + 1 < cap) dst[n++] = tmp[--k];
        } else if (c == 's') {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "";
            while (*s && n + 1 < cap) dst[n++] = *s++;
        }
    }
    va_end(ap);
    dst[n] = 0;
    return n;
}

/* ------------------------------------------------------------------ */
/* overlay state                                                       */
/* ------------------------------------------------------------------ */
#define NEUTRAL_WORD (9u | (9u << 5) | (9u << 10) | (9u << 15) | (0u << 20) | (10u << 24))
#define ADJ_COUNT 6

/* 六项，和内核 zvc_pack_adjust 的字段一一对应：
 *   contrast / saturation / highlights / shadows / fade / strength10
 * 锐度**没有做**：内核那 32 位（5/5/5/5/4/8）已经排满，没有它的位置；
 * 要真做得另走原厂创意风格通道（写相机持久设置），不在本浮层范围内。 */
static const char *const adj_names[ADJ_COUNT] = {
    "对比度", "饱和度", "高光", "阴影", "褪色", "强度"
};

/* 各项取值范围（与内核 zvc_adjust_valid 对齐）：
 *   褪色 0..9、强度 1..10、其余 -9..9。 */
#define ADJ_ROW_FADE     4
#define ADJ_ROW_STRENGTH 5

static void adj_range(int row, int *lo, int *hi)
{
    if (row == ADJ_ROW_FADE)           { *lo = 0; *hi = 9;  }
    else if (row == ADJ_ROW_STRENGTH)  { *lo = 1; *hi = 10; }
    else                               { *lo = -9; *hi = 9; }
}

struct adj_state {
    int active, sel, menu_latch;
    int pending_tune, main_ignored;
    int pending_row, pending_op;
    int *v;                    /* 始终指向 adj_bank[g_sel_slot] */
};

/* 每个槽各有一份微调参数：0 = 原片，1..18 = 档。
 * adj.v 是「当前槽那一行」的指针，所以所有 adj.v[i] 的读写代码都不用改，
 * 切档只是把指针挪过去 —— 这是让每个滤镜各自保存微调的最小改法。 */
#define ADJ_BANK_N 20
static int adj_bank[ADJ_BANK_N][ADJ_COUNT];

static struct adj_state adj = { .v = adj_bank[0] };

__attribute__((visibility("default")))
volatile uint32_t a7c_look_dbg_v1[8];

static int menu_pressed(void *keys)
{
    if (!event_status) return -1;
    return event_status(keys, 2, MENU_EVENT, 0);
}

static uint32_t adj_pack(void)
{
    /* 六个字段和内核 zvc_unpack_adjust 一一对应，32 位正好排满。 */
    uint32_t w = (uint32_t)(adj.v[0] + 9)
               | ((uint32_t)(adj.v[1] + 9) << 5)
               | ((uint32_t)(adj.v[2] + 9) << 10)
               /* 阴影字段要取反：内核语义是「数值越大阴影越轻」，而 UI 上
                * 用户期望「加数值 = 阴影更重」。实测确认过方向，所以发出去时
                * 用 9-v 代替 v+9（v=0 仍落在中性 9，范围仍是 0..18）。
                * 其余五项方向正常，不要跟着改。 */
               | ((uint32_t)(9 - adj.v[3]) << 15)
               | ((uint32_t)adj.v[4] << 20)
               | ((uint32_t)adj.v[ADJ_ROW_STRENGTH] << 24);
    return w;
}

/* FD_APPLY: the kernel hook reads argument registers, never a buffer. */
static int lay_apply(int slot, uint32_t word)
{
    register uint32_t r0 __asm__("r0") = 0x7E5Du;
    register uint32_t r1 __asm__("r1") = word;
    register uint32_t r2 __asm__("r2") = (uint32_t)(slot < 0 ? 0 : slot);
    register uint32_t r7 __asm__("r7") = 4u; /* __NR_write */
    __asm__ volatile("svc #0" : "+r"(r0)
                     : "r"(r1), "r"(r2), "r"(r7) : "memory");
    a7c_look_dbg_v1[4] = r0;
    return (int)r0;
}

#define SYS_fork 2u
#define SYS_execve 11u
#define SYS_exit 1u

static uint32_t g_last_reload;
static int g_sel_slot;               /* 当前选中的 look 槽（0=关）；ui 在后面才声明 */

/* 切档 = 把 adj.v 指到新槽那一行。旧槽的参数因为一直实时写在 adj.v 里，
 * 所以不需要额外「保存」动作。 */
static void set_slot(int slot)
{
    if (slot < 0) slot = 0;
    if (slot >= ADJ_BANK_N) slot = ADJ_BANK_N - 1;
    g_sel_slot = slot;
    adj.v = adj_bank[slot];
}

/* 所有槽的微调参数回到默认（六项 0，强度 10）。只在 attach 时调一次。 */
static void adj_bank_init(void)
{
    for (int s = 0; s < ADJ_BANK_N; s++) {
        lk_memset(adj_bank[s], 0, sizeof adj_bank[0]);
        adj_bank[s][ADJ_ROW_STRENGTH] = 10;
    }
    adj.v = adj_bank[0];
}

/* 「加载SD」：原来是 fork+execve zvc_all_sel1.elf 灌 18 档。
 *
 * 现在不能这么干了：LUT 由开机时 lut_load 整批灌入并提交 catalog，
 * 再跑 zvc_all_sel1.elf 等于在**已提交**的目录上重开事务，会把模块状态搞坏
 * —— 实测连点几次后，浮层第二次呼出必崩（av-cam 拿到坏数据）。
 *
 * 改为：只把当前选中的槽重新 apply 一次（幂等、零风险）。
 * 真正的「重新从 SD 载入」需要重启相机，那属于部署流程，不该放在菜单里。 */
static void reload_lut_from_sd(void)
{
    uint32_t now = now_ms();
    if ((uint32_t)(now - g_last_reload) < 1500u) return;
    g_last_reload = now;
    dbg_mark('L');
    if (g_sel_slot > 0)
        lay_apply(g_sel_slot, adj_pack());
}

/* 全部复原：6项微调归默认 + 关闭 look */
/* 重置 = 回到原片 + 所有微调项归默认（强度回 100%） */
/* 单击「重置」：把六项微调归默认，**档位保持不变**。
 * 和长按的区别就在这里 —— 长按连档位一起回「原片」。 */
static void reset_current(void)
{
    lk_memset(adj.v, 0, sizeof adj_bank[0]);
    adj.v[ADJ_ROW_STRENGTH] = 10;
    if (g_sel_slot > 0) {
        int rc = lay_apply(g_sel_slot, adj_pack());
        a7c_look_dbg_v1[rc ? 7 : 6]++;
    }
    dbg_mark('r');            /* r = 单项/当前档重置（小写，区别于长按的 R） */
}

/* 长按「重置」：六项归默认 + 档位回原片 + 清掉当前选择。 */
static void reset_all(void)
{
    adj_bank_init();          /* 所有槽的微调都回默认，adj.v 指回 bank[0] */
    adj.sel = 0;
    set_slot(0);
    a7c_look_dbg_v1[3] = 0;
    {
        int rc = lay_apply(0, adj_pack());
        a7c_look_dbg_v1[rc ? 7 : 6]++;
    }
    dbg_mark('R');
}

static int lay_slot(int slot)
{
    return lay_apply(slot, NEUTRAL_WORD);
}

/* 面板索引：0..ADJ_COUNT-1 是行底板（微调页 7 行要用到 panels[6]），
 * 其余（底部按钮/页签/信息行/状态条）全部排在它之后。
 * 以前是 LOOK_VISIBLE 基，ADJ_COUNT 从 6 涨到 7 后会和按钮抢 panels[6]。 */
#define P_BTN(i)  (ADJ_COUNT + (i))
#define P_TAB(i)  (ADJ_COUNT + 3 + (i))
#define P_STR     (ADJ_COUNT + 6)
/* labels 索引同样要用 ADJ_COUNT 基：行名占 labels[2 .. 1+ADJ_COUNT]，
 * 第 7 行正好落在 labels[8]，而 8 原来是底部按钮文字（2+LOOK_VISIBLE）。
 * 不改的话第 7 行「强度」会被 draw_footer 抢走 —— 实测就是那行没文字。 */
#define L_TAB(i)  (ADJ_COUNT + 8 + (i))
#define L_STR(i)  (ADJ_COUNT + 11 + (i))
#define L_ADJ(i)  (ADJ_COUNT + 14 + (i))
/* 左上角状态条（参考项目的 Live Badge）：面板 + 强调条 + 文字 */
#define P_BADGE     (ADJ_COUNT + 7)
#define P_BADGE_ACC (ADJ_COUNT + 8)
/* 注意：draw_footer 的按钮标签是 labels[2+LOOK_VISIBLE .. 4+LOOK_VISIBLE]，
 * 所以状态条必须排在其后，否则会被「应用」按钮抢走（LOOK_VISIBLE 从 5 改 6
 * 时 10 正好撞上，表现为状态条底板在、文字没了）。 */
#define L_BADGE     (ADJ_COUNT + 5)

static struct {
    void *system, *keys, *layer, *ticker, *ticker_layer;
    void *background, *card_border, *card_panel, *header_accent, *header_divider;
    void *panels[LOOK_VISIBLE + 10], *accents[ADJ_COUNT];
    void *labels[ADJ_COUNT + 21];      /* L_ADJ(ADJ_COUNT-1) 用到 ADJ_COUNT+20 */
    void *adj_bg, *btn_tune, *btn_tune_label, *btn_back, *btn_back_label;
    void *hamb_bg, *hamb_bar[3];       /* 左下角三横线按钮（常驻取景界面） */
    int hamb_shown;
    void *adj_rows[ADJ_COUNT], *adj_labels[ADJ_COUNT * 2];
    void *adj_minus[ADJ_COUNT], *adj_plus[ADJ_COUNT];
    void *adj_minus_label[ADJ_COUNT], *adj_plus_label[ADJ_COUNT];
    char adj_texts[ADJ_COUNT][48];
    uint32_t layer_id, ticker_layer_id, tid, started, last_tick, ticks, last_menu, last_touch;
    int attached, running, init_done;
    int touch_tracking;
    int touch_row;
    uintptr_t vtable[42];
    struct look_menu menu;
    char texts[LOOK_VISIBLE + 8][88];
    ctor_fn widget_ctor, panel_ctor, label_ctor;
    layer_id_fn set_layer;
    position_fn set_position;
    size_fn panel_size, label_size;
    text_fn set_text;
    halign_fn set_halign;           /* GEN_Label::setHorizontalAlign：0=左 1=中 2=右 */
    color_fn set_color;
    bool_fn layer_active, layer_clear, set_animate;
    unary_fn move_last;
    id_fn make_id;
    create_layer_fn create_layer;
    mouse_position_fn mouse_position;
    mouse_state_fn mouse_state;
    post_move_fn post_move;
    post_btn_fn post_press, post_release;
    void **p_viewmgr;               /* libObj 导出的 pViewManager 全局指针 */
    font_fn set_font;
} ui;

/* SD 文件接口（libInfraFsys，按符号名 dlsym；声明提前到 resolve 之前） */
/* **签名已由反汇编确认**（libInfraFsys.so，VA 0x04adfe88 / 0x04ae0074）：
 *     int Fsys_FindFirst(const char *path, u32 attr_mask, void *findinfo);
 *     int Fsys_FindNext(void *findinfo);
 * 依据：
 *   FindFirst 里 `mov r8, r1` 之后把 r1 当**值**继续传（mov r3, r8），
 *   而 r2 被 `str r6,[sp]` 当作 findinfo 传给内部实现；
 *   接着 `movw r2,#0x828 / blx memset` —— **函数内部自己把 findinfo 清零**。
 *   FindNext 只读 r0，且直接 `ldrb r6,[r0,#0xa]`，说明 r0 就是 findinfo。
 * 所以循环里**绝不能再清零 g_fd**：那会把 FindFirst 填好的遍历状态抹掉，
 * FindNext 只能失败 —— 这就是「目录里有几个文件都只列第一个」的真因。 */
typedef int (*findfirst_fn)(const char *, uint32_t, void *);
typedef int (*findnext_fn)(void *);
typedef int (*fsys_open_fn)(const char *, uint32_t *, uint32_t);
typedef int (*fsys_read_fn)(uint32_t, void *, int);
typedef int (*fsys_close_fn)(uint32_t);

static findfirst_fn F_FindFirst;
static findnext_fn  F_FindNext;
static fsys_open_fn F_Open;
static fsys_read_fn F_Read;
static fsys_close_fn F_Close;
static unsigned char g_fd[0x828];

/* 当前 catalog 的内容：导入包后填充。g_cat_n=0 表示还没导入，
 * 此时滤镜页回退到内置 18 档的写死名字（分组仍可用）。
 * 声明提前到 strip_text 之前，因为绘制函数要读它。 */
static int  g_cat_n;
static char g_cat_name[19][24];

/* 内核 catalog 有几档、叫什么，用户态只有清单文件这一个信息源（模块没有
 * 「查询档数」的接口，FD_STAT 只 printk）。
 * 三方必须同步：a7c_lut_apply.py 灌包时写、浮层自己导入时写、浮层启动时读。
 * 不同步的表现就是「工具灌了 4 档，滤镜页还显示 18 个内置名字」。 */
#define MANIFEST_PATH "/setting/zvc/a7c_looks.txt"

static void manifest_load(void)
{
    char b[600];
    long fd, n;
    int i = 0, k = 0;
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)MANIFEST_PATH, 0u, 0u);
    if (fd < 0) return;
    n = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)b, (uint32_t)(sizeof b - 1));
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    if (n <= 0) return;
    b[n] = 0;
    while (i < (int)n && k < 19) {
        int j = 0;
        while (i < (int)n && b[i] >= '0' && b[i] <= '9') i++;   /* 跳过槽号 */
        if (i < (int)n && b[i] == '\t') i++;
        while (i < (int)n && b[i] != '\n' && b[i] != '\r' && j < 23)
            g_cat_name[k][j++] = b[i++];
        g_cat_name[k][j] = 0;
        if (j > 0) k++;
        while (i < (int)n && b[i] != '\n') i++;
        if (i < (int)n) i++;
    }
    if (k > 0) g_cat_n = k;
    dbg_mark('L');
}

static void manifest_write(void)
{
    char b[600];
    int n = 0, i;
    long fd;
    for (i = 0; i < g_cat_n && n < (int)sizeof b - 32; i++)
        n += (int)lk_snprintf(b + n, sizeof b - (size_t)n, "%d\t%s\n", i, g_cat_name[i]);
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)MANIFEST_PATH, 0x241u, 0644u);
    if (fd < 0) return;
    sys3(SYS_write, (uint32_t)fd, (uint32_t)(uintptr_t)b, (uint32_t)n);
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
}

static void *api(const char *name);
static int resolve(void);

static void *api(const char *name)
{
    return g_dlsym ? g_dlsym((void *)0, name) : 0;
}

static int resolve(void)
{
#define API(member, name) do { ui.member = (void *)api(name); if (!ui.member) return -1; } while (0)
    API(widget_ctor, "_ZN2ux6wgtsys6WidgetC1Ev");
    API(panel_ctor, "_ZN9GEN_PanelC1Ev");
    API(label_ctor, "_ZN9GEN_LabelC1Ev");
    API(set_layer, "_ZN2ux6wgtsys6Widget10setLayerIDERKNS_4core2IDE");
    API(set_position, "_ZN2ux6wgtsys6Widget11setLocalPosERKNS_4core7Vector2E");
    API(panel_size, "_ZN9GEN_Panel7setSizeEff");
    API(label_size, "_ZN9GEN_Label7setSizeEff");
    API(set_text, "_ZN9GEN_Label13setTextDirectEPKc");
    API(set_halign, "_ZN9GEN_Label18setHorizontalAlignEj");
    API(set_font, "_ZN9GEN_Label7setFontEj");
    API(set_color, "_ZN9GEN_Panel14setColorDirectERKN6stella6CColorE");
    API(layer_active, "_ZN2ux6wgtsys5Layer9setActiveEb");
    API(layer_clear, "_ZN2ux6wgtsys5Layer8setClearEb");
    API(set_animate, "_ZN2ux6wgtsys10WidgetBase10setAnimateEb");
    API(move_last, "_ZN2ux6wgtsys9LayerBase8moveLastEv");
    API(make_id, "_ZN2ux4core2ID5genIDEPKc");
    API(create_layer, "_ZN2ux6wgtsys12WidgetSystem11createLayerERKNS_4core2IDE");
    API(mouse_position, "_ZNK2ux6wgtsys12WidgetSystem24getMousePosInFramebufferEhRsS2_");
    API(mouse_state, "_ZNK2ux6wgtsys12WidgetSystem13getMouseStateEhh");
    /* 这三个缺一不可；缺了就置空，探针自动跳过，不影响其它功能 */
    ui.post_move = (post_move_fn)api("_ZN2ux6wgtsys12WidgetSystem13postMouseMoveEhssNS_4core8MsecTimeE");
    ui.post_press = (post_btn_fn)api("_ZN2ux6wgtsys12WidgetSystem14postMousePressEhhNS_4core8MsecTimeE");
    ui.post_release = (post_btn_fn)api("_ZN2ux6wgtsys12WidgetSystem16postMouseReleaseEhhNS_4core8MsecTimeE");
    /* Q = 三个投递入口全部解析成功；q = 有缺失（探针会自动跳过） */
    dbg_mark((ui.post_move && ui.post_press && ui.post_release) ? 'Q' : 'q');
    ui.p_viewmgr = (void **)api("pViewManager");
    dbg_mark(ui.p_viewmgr ? 'V' : 'v');

    /* SD 文件接口：缺了只影响「导入」页，不影响浮层本身 */
    F_FindFirst = (findfirst_fn)api("Fsys_FindFirst");
    F_FindNext  = (findnext_fn) api("Fsys_FindNext");
    F_Open      = (fsys_open_fn)api("Fsys_Open");
    F_Read      = (fsys_read_fn)api("Fsys_Read");
    F_Close     = (fsys_close_fn)api("Fsys_Close");
    dbg_mark((F_FindFirst && F_FindNext && F_Open && F_Read && F_Close) ? 'F' : 'f');
#undef API
    event_status = (event_status_fn)api("_ZN10InfraInput14GetEventStatusEiiP16_InfraInputEvent");
    if (!event_status) return -1;
    get_instance_fn = (key_inst_fn)api("_ZN10InfraInput11GetInstanceEv");
    if (!get_instance_fn) return -1;
    return 0;
}

#define TRACE_PATH "/setting/zvc/look-touch.log"
static int trace_fd = -2;
static unsigned trace_lines;

static void trace_event(int state, int x, int y)
{
    if (trace_lines >= 240) return;
    if (trace_fd == -2) {
        long fd = sys3(SYS_open, (uint32_t)(uintptr_t)TRACE_PATH,
                       O_WRONLY_CREAT_APPEND, 0644u);
        trace_fd = (int)fd;
        trace_lines = 0;
    }
    if (trace_fd < 0) return;
    char buf[64];
    unsigned n = lk_snprintf(buf, sizeof buf,
                             "s=%d x=%d y=%d v=%d t=%d b=%d p=%d\n",
                             state, x, y, ui.menu.visible, ui.menu.touching,
                             ui.menu.btn, ui.menu.page);
    if (n) sys3(SYS_write, (uint32_t)trace_fd, (uint32_t)(uintptr_t)buf, n);
    trace_lines++;
}

/* 命中动作时单独记一行，带 index，用来判断末页三行到底点没点进去。 */
static void trace_applied(int idx, unsigned change, int saved_sel)
{
    if (trace_fd < 0) return;
    char buf[80];
    unsigned n = lk_snprintf(buf, sizeof buf, "HIT idx=%d ch=%u row=%d sel=%d top=%d\n",
                             idx, change, saved_sel, ui.menu.sel,
                             look_menu_top(&ui.menu));
    if (n) sys3(SYS_write, (uint32_t)trace_fd, (uint32_t)(uintptr_t)buf, n);
}

/* 文字宽度估算（px）。为什么需要它：
 * GEN_Label 的文字恒定居中于自己的框，`setHorizontalAlign` 传 0/1 会让文字
 * 直接消失（属性块 +0x2c0 与内部排版状态深度耦合，三种时机全试过，见
 * docs/05 §44）。所以"靠左"唯一可行的做法是**把框宽设成文字宽**——框里没有
 * 余量，居中就等于左对齐，完全不碰对齐字段。
 * 字号约 22px，由 `"01/06"` 五个字符刚好填满 56px 反推（数字宽 ≈ 11px、
 * 中文全角 ≈ 22px）。末尾 +6 是安全余量：宁可文字比目标左边缘偏右 3px，
 * 也不要因为估大而把字切掉。 */
static int fg_count(const char *s)
{
    int n = 0;
    if (!s) return 0;
    while (*s) {
        if (((unsigned char)*s & 0xc0) == 0xc0) n++;
        s++;
    }
    return n;
}

/* 全角字符宽度（px）：运行期可从 /tmp/jiritsu/look_pxw 读取，
 * 方便在不重编的情况下校准中文名的左对齐误差。 */
#define PXW_PATH "/tmp/jiritsu/look_pxw"
static int g_fwp = 21;      /* 全角（中文）单字宽，2026-12-08 实测校准 */
static int g_fwa = 11;      /* 小写字母单字宽 */
static int g_fwu = 11;      /* 大写字母单字宽，实测 13 偏大 */

static void pxw_poll(uint32_t now)
{
    static uint32_t last;
    long fd, n;
    char b[8];
    int i, v = 0;
    if ((uint32_t)(now - last) < 400u) return;
    last = now;
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)PXW_PATH, 0u, 0u);
    if (fd < 0) { g_fwp = 22; return; }
    n = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)b, 7u);
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    if (n <= 0) return;
    for (i = 0; i < n && b[i] >= '0' && b[i] <= '9'; i++) v = v * 10 + (b[i] - '0');
    if (v >= 14 && v <= 28) g_fwp = v;
    /* 第二个旋钮：小写字母宽度 */
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)"/tmp/jiritsu/look_pxa", 0u, 0u);
    if (fd < 0) { g_fwa = 11; return; }
    n = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)b, 7u);
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    if (n <= 0) return;
    v = 0;
    for (i = 0; i < n && b[i] >= '0' && b[i] <= '9'; i++) v = v * 10 + (b[i] - '0');
    if (v >= 6 && v <= 16) g_fwa = v;
    /* 第三个旋钮：大写字母宽度 */
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)"/tmp/jiritsu/look_pxu", 0u, 0u);
    if (fd < 0) { g_fwu = 13; return; }
    n = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)b, 7u);
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    if (n <= 0) return;
    v = 0;
    for (i = 0; i < n && b[i] >= '0' && b[i] <= '9'; i++) v = v * 10 + (b[i] - '0');
    if (v >= 8 && v <= 18) g_fwu = v;
}

static int text_px(const char *s)
{
    int w = 0;
    if (!s) return 0;
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c >= 0xc0) {                        /* UTF-8 多字节首字节 = 全角 */
            w += g_fwp;
            while (((unsigned char)*s & 0xc0) == 0x80) s++;
        } else if (c == ' ') {
            w += 6;
        } else if (c >= '0' && c <= '9') {
            w += 11;
        } else if (c >= 'A' && c <= 'Z') {
            w += g_fwu;
        } else if (c >= 'a' && c <= 'z') {
            w += g_fwa;
        } else {
            w += 9;                             /* | / : _ - 等 */
        }
    }
    return w + 6;
}

static void place(void *w, int label, int x, int y, int width, int height)
{
    const float xy[2] = {(float)x, (float)y};
    ui.set_position(w, xy);
    (label ? ui.label_size : ui.panel_size)(w, (float)width, (float)height);
}

static void *make(int label)
{
    void *p = lk_calloc(label ? 0x400u : 0x200u);
    if (!p) return 0;
    (label ? ui.label_ctor : ui.panel_ctor)(p);
    if (label) {
        static const uint32_t attributes[6] = {
            0x02076000u, 0x0207a00fu, 0x0207a000u,
            0x02066027u, 0x02076002u, 0xffffffffu
        };
        lk_memcpy((unsigned char *)p + 0x2b4, attributes, sizeof attributes);
        ui.set_font(p, attributes[0]);
        if (!*(void **)((unsigned char *)p + 0x1f4)) return 0;
    }
    ui.set_layer(p, &ui.layer_id);
    return p;
}

/* 只创建、不绑图层。**必须先绑一次且只绑一次**：之前写成 make() 再 set_layer
 * 绑第二个图层，控件会同时挂在两个图层上，合成时重复绘制/释放 ——
 * 这是「加了按钮之后偶发卡死」的根因。 */
static void *make_raw(int label)
{
    void *p = lk_calloc(label ? 0x400u : 0x200u);
    if (!p) return 0;
    (label ? ui.label_ctor : ui.panel_ctor)(p);
    if (label) {
        static const uint32_t attributes[6] = {
            0x02076000u, 0x0207a00fu, 0x0207a000u,
            0x02066027u, 0x02076002u, 0xffffffffu
        };
        lk_memcpy((unsigned char *)p + 0x2b4, attributes, sizeof attributes);
        ui.set_font(p, attributes[0]);
        if (!*(void **)((unsigned char *)p + 0x1f4)) return 0;
    }
    return p;
}

/* 建到指定图层（只绑一次）—— 左下角按钮要挂在常驻的 ticker 图层上 */
static void *make_in(int label, uint32_t *lid)
{
    void *p = make_raw(label);
    if (p) ui.set_layer(p, lid);
    return p;
}

/* 浮层整体不透明度：0 = 全透明，255 = 完全不透明。
 * 只作用于「面」（底板/卡片/行底/状态条），文字层保持不透明，避免糊在取景上看不清。
 * 96 ≈ 38%：比原来的 128（50%）再透一档，取景时更不挡画面。
 * 注意 C_BORDER / C_CELL 等都是 UI_ALPHA + N，改这一个值它们会一起变。 */
#define UI_ALPHA 96

static const unsigned char C_BG[4] = {6, 8, 11, UI_ALPHA};
static const unsigned char C_BORDER[4] = {54, 62, 74, UI_ALPHA + 30};
static const unsigned char C_CARD[4] = {6, 8, 11, UI_ALPHA};
static const unsigned char C_CELL[4] = {19, 23, 30, UI_ALPHA + 6};
/* 选中行：整体降到 96 之后原来的 {30,36,46,116} 和普通行几乎分不出来，
 * 这里把 RGB 提亮一档、alpha 拉到 176，保证在取景画面上也一眼能看出选中哪行。 */
static const unsigned char C_CELL_SEL[4] = {52, 62, 80, 176};
static const unsigned char C_CELL_PRESSED[4] = {234, 114, 36, UI_ALPHA + 90};
static const unsigned char C_ACCENT[4] = {234, 106, 28, 255};
static const unsigned char C_DIV[4] = {58, 66, 78, UI_ALPHA + 20};
static const unsigned char C_MUTED[4] = {68, 76, 90, UI_ALPHA + 10};
static const unsigned char C_CLEAR[4] = {0, 0, 0, 0};
static const unsigned char C_ADJ_ROW[4] = {19, 23, 30, 110};
static const unsigned char C_ADJ_ROW_SEL[4] = {30, 36, 46, 160};
static const unsigned char C_ADJ_BTN[4] = {54, 62, 74, 255};
static const unsigned char C_ADJ_TEXT_BG[4] = {30, 36, 46, 255};
static const unsigned char C_ADJ_TEXT_SEL[4] = {58, 44, 24, 255};

#define ADJ_TUNE_X 160
#define ADJ_TUNE_Y 400
#define ADJ_TUNE_W 96
#define ADJ_TUNE_H 36
#define ADJ_PANEL_X 0
#define ADJ_PANEL_Y 56
#define ADJ_PANEL_W 300
#define ADJ_PANEL_H 300
#define ADJ_ROW_Y0 80
#define ADJ_ROW_STEP 36
#define ADJ_ROW_H 30
#define ADJ_LABEL_X 24
#define ADJ_MINUS_X 140
#define ADJ_MINUS_W 36
#define ADJ_VALUE_X 206
#define ADJ_VALUE_W 70
#define ADJ_PLUS_X 240
#define ADJ_PLUS_W 36
#define ADJ_BACK_X 212
#define ADJ_BACK_Y 306
#define ADJ_BACK_W 80
#define ADJ_BACK_H 32

/* op: 1=minus, 2=plus, 3=back; row 0..ADJ_COUNT-1 or -1. */
static int adj_hit(int x, int y, int *row, int *op)
{
    if (x >= ADJ_BACK_X && x < ADJ_BACK_X + ADJ_BACK_W &&
        y >= ADJ_BACK_Y && y < ADJ_BACK_Y + ADJ_BACK_H) {
        *row = -1; *op = 3; return 1;
    }
    for (int i = 0; i < ADJ_COUNT; i++) {
        int ry = ADJ_ROW_Y0 + i * ADJ_ROW_STEP;
        if (y < ry || y >= ry + ADJ_ROW_H) continue;
        if (x >= ADJ_MINUS_X && x < ADJ_MINUS_X + ADJ_MINUS_W) {
            *row = i; *op = 1; return 1;
        }
        if (x >= ADJ_PLUS_X && x < ADJ_PLUS_X + ADJ_PLUS_W) {
            *row = i; *op = 2; return 1;
        }
        *row = i; *op = 0; return 1;
    }
    return 0;
}

static void draw(void);

static void draw_adjust(void)
{
    place(ui.adj_bg, 0, ADJ_PANEL_X, ADJ_PANEL_Y, ADJ_PANEL_W, ADJ_PANEL_H);
    ui.set_color(ui.adj_bg, C_CARD);
    for (int i = 0; i < ADJ_COUNT; i++) {
        int y = ADJ_ROW_Y0 + i * ADJ_ROW_STEP;
        int on = (i == adj.sel);
        place(ui.adj_rows[i], 0, ADJ_LABEL_X - 4, y + 2, 104, ADJ_ROW_H - 4);
        ui.set_color(ui.adj_rows[i], on ? C_ADJ_TEXT_SEL : C_ADJ_TEXT_BG);
        place(ui.adj_labels[i], 1, ADJ_LABEL_X, y + 5, 100, 24);
        ui.set_text(ui.adj_labels[i], adj_names[i]);
        place(ui.adj_minus[i], 0, ADJ_MINUS_X, y + 4, ADJ_MINUS_W, ADJ_ROW_H - 8);
        ui.set_color(ui.adj_minus[i], C_ADJ_BTN);
        place(ui.adj_plus[i], 0, ADJ_PLUS_X, y + 4, ADJ_PLUS_W, ADJ_ROW_H - 8);
        ui.set_color(ui.adj_plus[i], C_ADJ_BTN);
        place(ui.adj_minus_label[i], 1, ADJ_MINUS_X + 14, y + 9, 20, 22);
        ui.set_text(ui.adj_minus_label[i], "-");
        place(ui.adj_plus_label[i], 1, ADJ_PLUS_X + 14, y + 9, 20, 22);
        ui.set_text(ui.adj_plus_label[i], "+");
        lk_memset(ui.adj_texts[i], 0, sizeof ui.adj_texts[i]);
        lk_snprintf(ui.adj_texts[i], sizeof ui.adj_texts[i], "%d", adj.v[i]);
        place(ui.adj_labels[ADJ_COUNT + i], 1, ADJ_VALUE_X - 20, y + 5, 44, 24);
        ui.set_text(ui.adj_labels[ADJ_COUNT + i], ui.adj_texts[i]);
    }
    place(ui.btn_back, 0, ADJ_BACK_X, ADJ_BACK_Y, ADJ_BACK_W, ADJ_BACK_H);
    ui.set_color(ui.btn_back, C_ADJ_ROW_SEL);
    lk_memset(ui.adj_texts[1], 0, sizeof ui.adj_texts[1]);
    lk_snprintf(ui.adj_texts[1], sizeof ui.adj_texts[1], "返回");
    place(ui.btn_back_label, 1, ADJ_BACK_X + 12, ADJ_BACK_Y + 6, 64, 24);
    ui.set_text(ui.btn_back_label, ui.adj_texts[1]);
}

static void adj_hide(void)
{
    place(ui.adj_bg, 0, 1000, 1000, 1, 1);
    ui.set_color(ui.adj_bg, C_CLEAR);
    place(ui.btn_back, 0, 1000, 1000, 1, 1);
    ui.set_color(ui.btn_back, C_CLEAR);
    place(ui.btn_back_label, 1, 1000, 1000, 1, 1);
    ui.set_text(ui.btn_back_label, "");
    for (int i = 0; i < ADJ_COUNT; i++) {
        place(ui.adj_rows[i], 0, 1000, 1000, 1, 1);
        ui.set_color(ui.adj_rows[i], C_CLEAR);
        place(ui.adj_minus[i], 0, 1000, 1000, 1, 1);
        ui.set_color(ui.adj_minus[i], C_CLEAR);
        place(ui.adj_plus[i], 0, 1000, 1000, 1, 1);
        ui.set_color(ui.adj_plus[i], C_CLEAR);
        place(ui.adj_minus_label[i], 1, 1000, 1000, 1, 1);
        ui.set_text(ui.adj_minus_label[i], "");
        place(ui.adj_plus_label[i], 1, 1000, 1000, 1, 1);
        ui.set_text(ui.adj_plus_label[i], "");
    }
    for (int i = 0; i < ADJ_COUNT * 2; i++) {
        place(ui.adj_labels[i], 1, 1000, 1000, 1, 1);
        ui.set_text(ui.adj_labels[i], "");
    }
}

static void adj_open(void)
{
    if (adj.active) return;
    adj.active = 1;
    adj.sel = 0;
    adj.menu_latch = 0;
    draw_adjust();
}

static void adj_close(void)
{
    if (!adj.active) return;
    adj.active = 0;
    adj.menu_latch = 0;
    adj_hide();
    draw();
}

static void strip_text(char *dst, size_t cap, int index)
{
    if (index < 0) { dst[0] = 0; return; }
    if (g_cat_n > 0) {
        if (index < g_cat_n) lk_snprintf(dst, cap, "%s", g_cat_name[index]);
        else dst[0] = 0;
        return;
    }
    {
        const char *name = index < LOOK_COUNT ? look_name(index) : 0;
        if (!name) { dst[0] = 0; return; }
        lk_snprintf(dst, cap, "%s", name);
    }
}


/* ---------------- SD 上的 LUT 包（B:/A7Cmod/A7CLUT/*.bin） ----------------
 * 真扫 SD：Fsys_FindFirst/FindNext 列目录，Fsys_Open/Read 读包体。
 * 选中后走内核的 **热事务** 把整包换进去（catalog 不必重启）：
 *   HOT_BEGIN  = 0x200 + N    arg = 旧 digest
 *   FD_LOAD    = 0x7E5C       write(packet, 2048)  × N
 *   HOT_SELECT = 0x240 + slot arg = 打包调参字（要求所有槽都灌满）
 *   HOT_COMMIT = 0x260        arg = 新 digest
 * 冷事务（0x100/0x101）只在 catalog 还空的时候用。
 */
#define LUT_DIR     "B:/A7Cmod/A7CLUT"
/* 实际生效的目录。盘符会随插拔变化（B: 可能变成 D:），sd_scan 扫到之后
 * 记在这里，lut_import 拼文件路径时用它，不再用写死的 LUT_DIR。 */
static char g_lut_root[40] = LUT_DIR;
#define DIGEST_PATH "/setting/zvc/a7c_digest"
#define BUILTIN_RAW "/setting/zvc/builtin18.raw"
#define BUILTIN_CNT 18
#define BUILTIN_DIGEST 0x8dc87a21u   /* crc32(36864 B raw)，PC 端算好写死 */

/* 2026-12-07：换成上游 default-18-film 的 18 档（富士/理光/徕卡/柯达/800T），
 * 名字用上游 short_names.h 的通俗简称。顺序必须和 raw 的 18 个报文一一对应。 */
static const char *const BUILTIN_NAMES[BUILTIN_CNT] = {
    "FL", "FL2", "FL3", "IN", "PT",
    "富士 Pro", "富士 CC", "富士 NC", "富士 RA", "富士 NN", "富士 AC",
    "GR 正片", "GR 负片",
    "徕卡 M9", "柯达 P400", "柯达 G200", "柯达 2383",
    "CineStill 800T"
};
#define LUT_MAX     18
#define LUT_NAME    40
#define LUT_ENTRY   2204u
#define LUT_HDR     20u
#define LUT_PKT     2048u

static struct {
    int count, page;
    int cur;                              /* 高亮行（相对当前页） */
    char name[LUT_MAX][LUT_NAME];         /* 不含 .bin 的文件名 */
} lut;

static int g_tab;                         /* 0=滤镜 1=微调 2=导入 */
static int g_lut_ok;                      /* 上次导入结果：0=成功 */
static uint32_t g_lut_digest;


static int lut_hex1(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static uint32_t le32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* finddata 里挑出形如 *.bin 的可打印串 */
/* finddata 里的名字字段有两种存法：短名（8.3）是 ASCII，长名是 UTF-16LE。
 * 只扫 ASCII 会漏掉 UTF-16 的条目（实测 "D:/A7Cmod" 就是 UTF-16，
 * 原来的 fd_name 返回 0，日志里显示 name=-）。这里补一遍 UTF-16LE。 */
static int fd_name16(const unsigned char *fd, char *out, int cap)
{
    int base;
    for (base = 0; base < 2; base++) {          /* UTF-16 可能落在奇/偶偏移 */
        int i;
        for (i = base; i + 8 < 0x828; i += 2) {
            if (fd[i] >= 0x20 && fd[i] < 0x7f && fd[i + 1] == 0) {
                int j = i, n = 0, q, m;
                char tmp[64];
                while (j + 1 < 0x828 && fd[j] >= 0x20 && fd[j] < 0x7f &&
                       fd[j + 1] == 0 && n < 63) {
                    tmp[n++] = (char)fd[j];
                    j += 2;
                }
                tmp[n] = 0;
                for (q = 0; q + 4 <= n; q++) {
                    if (tmp[q] == '.') {
                        char c1 = tmp[q + 1] | 0x20, c2 = tmp[q + 2] | 0x20,
                             c3 = tmp[q + 3] | 0x20;
                        if (c1 == 'b' && c2 == 'i' && c3 == 'n') {
                            for (m = 0; m <= n && m < cap - 1; m++) out[m] = tmp[m];
                            out[m] = 0;
                            return 1;
                        }
                    }
                }
            }
        }
    }
    return 0;
}

static int fd_name(const unsigned char *fd, char *out, int cap)
{
    int i;
    for (i = 0; i + 4 < 0x828; i++) {
        if (fd[i] >= 0x20 && fd[i] < 0x7f) {
            int j = i, n = 0;
            char tmp[64];
            while (j < 0x828 && fd[j] >= 0x20 && fd[j] < 0x7f && n < 63) tmp[n++] = (char)fd[j++];
            tmp[n] = 0;
            {
                int q;
                for (q = 0; q + 4 <= n; q++) {
                    if (tmp[q] == '.') {
                        char c1 = tmp[q+1] | 0x20, c2 = tmp[q+2] | 0x20, c3 = tmp[q+3] | 0x20;
                        if (c1 == 'b' && c2 == 'i' && c3 == 'n') {
                            int m;
                            for (m = 0; m <= n && m < cap - 1; m++) out[m] = tmp[m];
                            out[m] = 0;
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

/* ---- 扫描诊断（写到 /tmp/jiritsu/sd.txt，只用于定位路径/文件名问题） ---- */
#define SD_DUMP "/tmp/jiritsu/sd.txt"
static char g_sdbuf[4096];
static int  g_sd_len;

static void sd_put(const char *t)
{
    while (*t && g_sd_len < (int)sizeof g_sdbuf - 1) g_sdbuf[g_sd_len++] = *t++;
}
static void sd_dec(int v)
{
    char t[12]; int i = 0, neg = 0;
    if (v < 0) { neg = 1; v = -v; }
    if (!v) t[i++] = '0';
    while (v && i < 11) { t[i++] = (char)('0' + v % 10); v /= 10; }
    if (neg && g_sd_len < (int)sizeof g_sdbuf - 1) g_sdbuf[g_sd_len++] = '-';
    while (i) { char c = t[--i]; if (g_sd_len < (int)sizeof g_sdbuf - 1) g_sdbuf[g_sd_len++] = c; }
}
static void sd_hexb(unsigned char b)
{
    static const char H[] = "0123456789abcdef";
    if (g_sd_len < (int)sizeof g_sdbuf - 2) {
        g_sdbuf[g_sd_len++] = H[b >> 4];
        g_sdbuf[g_sd_len++] = H[b & 15];
    }
}
static void sd_flush(void)
{
    long fd = sys3(SYS_open, (uint32_t)(uintptr_t)SD_DUMP, 0x241u, 0644u);
    if (fd < 0) return;
    sys3(SYS_write, (uint32_t)fd, (uint32_t)(uintptr_t)g_sdbuf, (uint32_t)g_sd_len);
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
}

/* 扫一个目录（path 需含 /*），把条目收进 lut.name；tag 只用于 dump 前缀 */
static int scan_dir(const char *path, const char *tag)
{
    uint32_t i;
    int rc, guard, dumped = 0;
    int got_any = 0;

    for (i = 0; i < 0x828; i++) g_fd[i] = 0;
    rc = (int)F_FindFirst(path, 0x80u, g_fd);   /* 0x80 = 只要文件；函数内部会清零 g_fd */
    sd_put(tag); sd_put(" rc="); sd_dec(rc); sd_put("\n");
    if (rc != 0) return -2;

    for (guard = 0; guard < 16; guard++) {
        char nm[LUT_NAME];
        int got = fd_name(g_fd, nm, (int)sizeof nm);
        if (!got) got = fd_name16(g_fd, nm, (int)sizeof nm);
        sd_put("  "); sd_put(tag); sd_put(" name="); sd_put(got ? nm : "-");
        if (got) {
            got_any = 1;
            if (lut.count < LUT_MAX) {
                int L = 0, q;
                while (nm[L] && L < LUT_NAME - 1) L++;
                if (L > 4 && nm[L-4] == '.') nm[L-4] = 0;
                for (q = 0; q < LUT_NAME; q++) lut.name[lut.count][q] = nm[q];
                lut.count++;
            }
        } else if (!dumped) {
            /* 第一条解析失败就把原始 finddata 摊开，看真实结构 */
            unsigned o;
            sd_put("\n    raw:");
            for (o = 0; o < 0x140u; o++) {
                if ((o & 15u) == 0) sd_put("\n    ");
                else sd_put(" ");
                sd_hexb(g_fd[o]);
            }
            dumped = 1;
        }
        sd_put("\n");

        /* 不清零 g_fd —— FindNext 靠它保存的遍历状态继续下一条 */
        if ((int)F_FindNext(g_fd) != 0) break;
    }
    return got_any ? 1 : 0;
}

/* 扫 SD：先 B: 再 A:（A7C 只有一个槽，但盘符在不同固件上不一致） */
static int sd_scan(void)
{
    /* 路径一律用**字面量**（和 defer72 完全一致）。之前为了盘符自适应改成
     * 运行时拼字符串，FindFirst 直接返回 0x80003F02 —— 说明它对这个路径
     * 参数有额外要求（可能是缓冲区生命周期），不值得再猜。 */
    static const char *const PATHS[4] = {
        "B:/A7Cmod/A7CLUT/*",
        "A:/A7Cmod/A7CLUT/*",
        "C:/A7Cmod/A7CLUT/*",
        "D:/A7Cmod/A7CLUT/*",
    };
    static const char *const TAGS[4] = { "B", "A", "C", "D" };
    int k;
    lut.count = 0;
    lut.page = 0;
    lut.cur = 0;
    g_sd_len = 0;
    if (!F_FindFirst || !F_FindNext) { g_lut_ok = -1; return -1; }

    sd_put("== scan A7Cmod/A7CLUT ==\n");
    for (k = 0; k < 4 && lut.count == 0; k++) {
        scan_dir(PATHS[k], TAGS[k]);
        if (lut.count > 0) {
            /* 记住实际生效的目录（去掉末尾的 "/*"），导入时拼文件路径要用它 */
            int n = 0, j;
            while (PATHS[k][n]) n++;
            n -= 2;
            if (n > (int)sizeof g_lut_root - 1) n = (int)sizeof g_lut_root - 1;
            for (j = 0; j < n; j++) g_lut_root[j] = PATHS[k][j];
            g_lut_root[n] = 0;
        }
    }
    sd_put("total="); sd_dec(lut.count); sd_put("\n");
    sd_flush();
    return lut.count;
}

/* 读 digest（hex 文本，最长 8 位）；返回 0 表示没有记录 */
static uint32_t read_digest(void)
{
    char b[20];
    long fd, n, i;
    uint32_t v = 0;
    int k = 0;
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)DIGEST_PATH, 0u, 0u);
    if (fd < 0) return 0;
    n = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)b, 15u);
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    if (n <= 0) return 0;
    b[n] = 0;
    for (i = 0; i < n && k < 8; i++) {
        int d = lut_hex1(b[i]);
        if (d < 0) break;
        v = (v << 4) | (uint32_t)d;
        k++;
    }
    return k ? v : 0;
}

static void write_digest(uint32_t d)
{
    static const char H[] = "0123456789abcdef";
    char b[10];
    long fd;
    int i;
    for (i = 0; i < 8; i++) b[i] = H[(d >> (28 - i * 4)) & 15u];
    b[8] = '\n';
    b[9] = 0;
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)DIGEST_PATH, 0x241u, 0644u);
    if (fd < 0) return;
    sys3(SYS_write, (uint32_t)fd, (uint32_t)(uintptr_t)b, 9u);
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
}

/* ---- 内核热事务三个原语 ---- */
static long zvc_load(const void *pkt)
{
    register uint32_t r0 __asm__("r0") = 0x7E5Cu;
    register uint32_t r1 __asm__("r1") = (uint32_t)(uintptr_t)pkt;
    register uint32_t r2 __asm__("r2") = LUT_PKT;
    register uint32_t r7 __asm__("r7") = 4u;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return (long)r0;
}

static long zvc_cat(uint32_t arg, uint32_t cmd)
{
    register uint32_t r0 __asm__("r0") = 0x7E5Eu;
    register uint32_t r1 __asm__("r1") = arg;
    register uint32_t r2 __asm__("r2") = cmd;
    register uint32_t r7 __asm__("r7") = 4u;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return (long)r0;
}

/* 诊断：把 HOT_BEGIN / HOT_SELECT / HOT_COMMIT 三步的返回值一起落盘。
 * -8 只说明 COMMIT 失败，真正的原因往往在前一步（SELECT 被 -22 拒掉，
 * hot_prepared 就没置位，COMMIT 必然失败）。 */
static void cat_dbg3(const char *tag, long b, long sl, long c)
{
    char buf[96];
    int n = lk_snprintf(buf, sizeof buf, "%s begin=%d select=%d commit=%d\n",
                        tag, (int)b, (int)sl, (int)c);
    long fd = sys3(SYS_open, (uint32_t)(uintptr_t)"/tmp/jiritsu/lut_dbg.txt", 0x241u, 0644u);
    if (fd >= 0) {
        sys3(SYS_write, (uint32_t)fd, (uint32_t)(uintptr_t)buf, (uint32_t)n);
        sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    }
}

/* 诊断：catalog 事务为什么进不去。
 * HOT_BEGIN 的 arg 必须**等于内核当前的 catalog_digest**，而那个值只有内核知道；
 * 记录里的 a7c_digest 一旦和内核不同步（换过包、写入失败），热路径就 -22，
 * 退回冷路径又因为 catalog_count != 0 得 -16，最终表现为「失败 -6」。
 * MATCH（0x102）能验证某个 digest 是否等于内核值，所以这里把三项一起落盘。 */
static void dump_cat_dbg(const char *tag, uint32_t old)
{
    char b[160];
    int n;
    long m_old, m_zero, hb;
    m_old  = zvc_cat(old, 0x102u);                       /* MATCH old */
    m_zero = zvc_cat(0u,  0x102u);                       /* MATCH 0  */
    hb     = zvc_cat(old, 0x200u + BUILTIN_CNT);         /* 试探 HOT_BEGIN */
    if (hb == 0) zvc_cat(0u, 0x261u);                    /* 成功也要立刻 abort，别留 staging */
    n = lk_snprintf(b, sizeof b, "%s old=%x m_old=%d m_zero=%d hot=%d\n",
                    tag, old, (int)m_old, (int)m_zero, (int)hb);
    {
        long fd = sys3(SYS_open, (uint32_t)(uintptr_t)"/tmp/jiritsu/lut_dbg.txt", 0x241u, 0644u);
        if (fd >= 0) {
            sys3(SYS_write, (uint32_t)fd, (uint32_t)(uintptr_t)b, (uint32_t)n);
            sys3(SYS_close, (uint32_t)fd, 0u, 0u);
        }
    }
}

/* bundle 条目 → 2048 B 内核报文（与 zvc_decode_entry 一致） */
static unsigned char g_pkt[LUT_PKT];
static void decode_entry(const unsigned char *e, uint32_t slot)
{
    uint32_t i;
    for (i = 0; i < LUT_PKT; i++) g_pkt[i] = 0;
    /* slot_idx */
    g_pkt[0] = (unsigned char)(slot & 0xffu);
    g_pkt[1] = (unsigned char)((slot >> 8) & 0xffu);
    /* grid_enabled = e[100] & 1 */
    g_pkt[4] = (unsigned char)(e[100] & 1u);
    /* coef[8] @26：bundle 不携带这组数据，但**不能全填 0**。
     * 内核 build_color() 里：
     *     int neutral = i < 4 ? 0 : 128;
     *     value = neutral + (((look->coef[i] - neutral) * blend + 512) >> 10);
     * coef[0..3] 中性是 0，清零正确；
     * coef[4..7] 中性是 **128**，清零会让它在满强度下被算成 ~0，
     * 色度整体归零 → 画面变灰度（实测就是「SD 卡 LUT 全是黑白」）。
     * 这里把后四项填 128（int16 小端 = 0x0080）。 */
    for (i = 0; i < 4u; i++) {
        g_pkt[34 + i * 2u] = 128;
        g_pkt[35 + i * 2u] = 0;
    }
    for (i = 0; i < 18u; i++) g_pkt[8 + i] = e[112 + i];      /* matrix[9] */
    for (i = 0; i < 384u; i++) g_pkt[44 + i] = e[148 + i];    /* gamma96 */
    for (i = 0; i < 1620u; i++) g_pkt[428 + i] = e[532 + i];  /* grid1620 */
}

static unsigned char g_lutbuf[40000];

/* Fsys_Open 只认 B:/ 盘符路径；/setting/... 必须用 open(2) 读 */
static long read_posix(const char *path, unsigned char *buf, long cap)
{
    long fd = sys3(SYS_open, (uint32_t)(uintptr_t)path, 0u, 0u);
    long total = 0;
    if (fd < 0) return -2;
    for (;;) {
        long r;
        if (total >= cap) break;
        r = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)(buf + total),
                 (uint32_t)(cap - total));
        if (r < 0) { sys3(SYS_close, (uint32_t)fd, 0u, 0u); return -2; }
        if (r == 0) break;
        total += r;
    }
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    return total;
}

/* 内置 18 档：raw 原样灌（2048 B/档），保留 coef —— bundle 格式会把 coef 清零，
 * 而 coef 是色度系数，清零就变黑白（实测踩过）。 */
static int import_builtin(void)
{
    long n = read_posix(BUILTIN_RAW, g_lutbuf, (long)sizeof g_lutbuf);
    uint32_t old;
    long rc;
    if (n != (long)BUILTIN_CNT * 2048L) { g_lut_ok = -2; return -2; }

    old = read_digest();

    /* 同 lut_import：已经在驻留就不要重灌，省内核的 grid bank 配额 */
    if (zvc_cat(BUILTIN_DIGEST, 0x102u) == 0) {
        set_slot(1);
        ui.menu.sel = 1;
        ui.menu.page = 0;
        lay_apply(1, adj_pack());
        g_lut_ok = 0;
        dbg_mark('S');
        return 0;
    }

    rc = old ? zvc_cat(old, 0x200u + BUILTIN_CNT) : zvc_cat(0u, BUILTIN_CNT);
    if (rc != 0) {
        /* 上次导入中途失败会在内核留下 staging_count，之后 HOT_BEGIN 一律 -16，
         * 冷路径又被 catalog_count 挡着 —— 这就是「只能重启」的真相。
         * HOT_ABORT 只要 hot_staging 还是 1 就能清，清完重试一次即可自愈。 */
        zvc_cat(0u, 0x261u);
        rc = old ? zvc_cat(old, 0x200u + BUILTIN_CNT) : zvc_cat(0u, BUILTIN_CNT);
    }
    if (rc != 0 && old) { rc = zvc_cat(0u, BUILTIN_CNT); if (rc == 0) old = 0; }
    if (rc != 0) { dump_cat_dbg("builtin", old); g_lut_ok = -6; return -6; }

    for (uint32_t k = 0; k < BUILTIN_CNT; k++) {
        if (zvc_load(g_lutbuf + k * 2048u) != 0) {
            zvc_cat(0u, old ? 0x261u : 0x101u);
            g_lut_ok = -7;
            return -7;
        }
    }
    if (old) {
        long sl = zvc_cat(adj_pack(), 0x240u + 0u);
        long cm = zvc_cat(BUILTIN_DIGEST, 0x260u);
        cat_dbg3("builtin", rc, sl, cm);
        if (cm != 0) {
            zvc_cat(0u, 0x261u);   /* 同上：清掉 hot_prepared 残留 */
            g_lut_ok = -8;
            return -8;
        }
    } else {
        if (zvc_cat(BUILTIN_DIGEST, 0x100u) != 0) { g_lut_ok = -8; return -8; }
    }
    write_digest(BUILTIN_DIGEST);
    g_cat_n = BUILTIN_CNT;
    for (int k = 0; k < BUILTIN_CNT; k++)
        lk_snprintf(g_cat_name[k], 24, "%s", BUILTIN_NAMES[k]);
    manifest_write();
    set_slot(1);
    ui.menu.sel = 1;
    ui.menu.page = 0;
    lay_apply(1, adj_pack());
    g_lut_ok = 0;
    dbg_mark('I');
    return 0;
}

/* 按 UTF-8 边界拷贝，最多 cap-1 字节 */
static void copy_utf8(char *dst, const unsigned char *src, int cap)
{
    int i = 0;
    while (i < cap - 1 && src[i]) {
        unsigned char c = src[i];
        int n = (c < 0x80) ? 1
              : ((c & 0xE0) == 0xC0) ? 2
              : ((c & 0xF0) == 0xE0) ? 3
              : ((c & 0xF8) == 0xF0) ? 4 : 1;
        if (i + n > cap - 1) break;
        for (int k = 0; k < n; k++) dst[i + k] = (char)src[i + k];
        i += n;
    }
    dst[i] = 0;
}

/* 读整个文件，返回字节数（<0 失败） */
static long lut_read_file(const char *path, unsigned char *buf, long cap)
{
    uint32_t h = 0;
    long total = 0;
    int rc;
    if (!F_Open || !F_Read || !F_Close) return -1;
    rc = F_Open(path, &h, 1u);
    if (rc != 0 || !h) return -2;
    for (;;) {
        int r;
        if (total >= cap) break;
        r = F_Read(h, buf + total, (int)(cap - total));
        if (r <= 0) break;
        total += r;
    }
    F_Close(h);
    return total;
}

/* 把第 idx 个包灌进内核并切过去。返回 0 = 成功 */
static int lut_import(int idx)
{
    char path[96];
    const char *d = g_lut_root;
    const char *nm;
    int i = 0, j;
    long n, rc0 = 0;
    uint32_t ver, cnt, stride, digest, old;

    if (idx == 0) return import_builtin();      /* 00 = 内置 18 档 */
    if (idx < 1 || idx > lut.count) return -1;
    while (d[i] && i < 80) { path[i] = d[i]; i++; }
    if (i < 88 && (i == 0 || path[i - 1] != '/')) path[i++] = '/';
    nm = lut.name[idx - 1];
    for (j = 0; nm[j] && i < 88; j++) path[i++] = nm[j];
    path[i++] = '.'; path[i++] = 'b'; path[i++] = 'i'; path[i++] = 'n';
    path[i] = 0;

    n = lut_read_file(path, g_lutbuf, (long)sizeof g_lutbuf);
    if (n < (long)(LUT_HDR + LUT_ENTRY + 4)) { g_lut_ok = -2; return -2; }
    if (g_lutbuf[0] != 'Z' || g_lutbuf[1] != 'V' || g_lutbuf[2] != 'L'
        || g_lutbuf[3] != 'O' || g_lutbuf[4] != 'O' || g_lutbuf[5] != 'K'
        || g_lutbuf[6] != '0' || g_lutbuf[7] != '1') { g_lut_ok = -3; return -3; }

    ver    = le32(g_lutbuf + 8);
    cnt    = le32(g_lutbuf + 12);
    stride = le32(g_lutbuf + 16);
    if (ver != 2u || stride != LUT_ENTRY || cnt == 0u || cnt > LUT_MAX) {
        g_lut_ok = -4; return -4;
    }
    if (n != (long)(LUT_HDR + cnt * LUT_ENTRY + 4u)) { g_lut_ok = -5; return -5; }
    digest = le32(g_lutbuf + n - 4);

    old = read_digest();

    /* **先 MATCH**：内核已经是这个包就只切槽，不重灌。
     * 每次重灌 COMMIT 都会让内核的 hot_grid_banks 加一，而模块没拿到
     * vfree 符号，bank 不释放，累计到 MAX_HOT_GRID_BANKS(12) 之后
     * 所有带 grid 的包都会被 SELECT 以 -28 拒掉（表现为浮层 -8）。
     * 这是内核侧的硬上限，用户态只能靠「不重复灌」来省着用。 */
    if (zvc_cat(digest, 0x102u) == 0) {
        set_slot(1);
        ui.menu.sel = 1;
        ui.menu.page = 0;
        lay_apply(1, adj_pack());
        g_lut_ok = 0;
        dbg_mark('S');          /* S = 已在驻留，跳过重灌 */
        return 0;
    }

    /* 注意：bundle 尾部的 CRC32 不能当包的唯一标识 —— 实测两个内容不同
     * 的单档包算出了同一个 CRC（1004 字节差异）。所以这里不做「已驻留就
     * 跳过」的判断，每次都重灌；2 档只要几毫秒，换来的是绝不误判。 */
    {
        long rc = old ? zvc_cat(old, 0x200u + cnt) : zvc_cat(0u, cnt);
        rc0 = rc;
        if (rc != 0) {
            zvc_cat(0u, 0x261u);      /* 清上次残留的 staging，再试一次 */
            rc = old ? zvc_cat(old, 0x200u + cnt) : zvc_cat(0u, cnt);
        }
        if (rc != 0 && old) {
            /* 记录里的旧 digest 和内核实际不符（文件丢了/换过包），退回冷事务 */
            rc = zvc_cat(0u, cnt);
            if (rc == 0) old = 0;
        }
        if (rc != 0) { dump_cat_dbg("sd", old); g_lut_ok = -6; return -6; }
    }
    for (uint32_t k = 0; k < cnt; k++) {
        decode_entry(g_lutbuf + LUT_HDR + k * LUT_ENTRY, k);
        if (zvc_load(g_pkt) != 0) {
            zvc_cat(0u, old ? 0x261u : 0x101u);
            g_lut_ok = -7;
            return -7;
        }
    }
    if (old) {
        long sl = zvc_cat(adj_pack(), 0x240u + 0u);
        long cm = zvc_cat(digest, 0x260u);
        cat_dbg3("sd", rc0, sl, cm);
        if (cm != 0) {
            /* COMMIT 失败时 hot_prepared 会留在 1，之后每次 HOT_SELECT 都 -22，
             * 直到 abort 或重启。所以这里必须主动清一次。 */
            zvc_cat(0u, 0x261u);
            g_lut_ok = -8;
            return -8;
        }
    } else {
        if (zvc_cat(digest, 0x100u) != 0) { g_lut_ok = -8; return -8; }
    }
    write_digest(digest);
    g_lut_digest = digest;

    /* 把包里的档名读出来，滤镜页跟着变 */
    g_cat_n = (int)cnt;
    for (uint32_t k = 0; k < cnt; k++)
        copy_utf8(g_cat_name[k],
                  g_lutbuf + LUT_HDR + k * LUT_ENTRY + 32u, 24);
    manifest_write();

    /* 换了 catalog，旧槽的微调参数已经没有意义（同一个槽号现在对应另一款
     * 滤镜），不清的话新滤镜会带着上一包的参数上来，看起来像串档。 */
    adj_bank_init();
    set_slot(1);
    ui.menu.sel = 1;              /* 新 catalog 只有 cnt 档，旧 sel 可能越界 */
    ui.menu.page = 0;
    lay_apply(1, adj_pack());
    g_lut_ok = 0;
    dbg_mark('I');
    return 0;
}

static void lut_open(void)
{
    int n = sd_scan();
    g_tab = 2;
    dbg_mark(n >= 0 ? 'M' : 'm');
}

static void draw_footer(const char *b1, const char *b2, const char *b3);
static void draw_chrome(void);

static void draw_lut(void)
{
    draw_chrome();
    int btn_lab = 2 + ADJ_COUNT;
    int total = lut.count + 1;                  /* 0 = 内置18款 */
    int pages = (total + LOOK_VISIBLE - 1) / LOOK_VISIBLE;
    if (pages < 1) pages = 1;

    lk_snprintf(ui.texts[0], sizeof ui.texts[0], "LUT 导入");
    place(ui.labels[0], 1, TAB_X0, 26, text_px(ui.texts[0]), 24);
    ui.set_text(ui.labels[0], ui.texts[0]);
    lk_snprintf(ui.texts[1], sizeof ui.texts[1], "%02d/%02d", lut.page + 1, pages);
    place(ui.labels[1], 1, STRIP_X1 - 56, 26, 56, 24);
    ui.set_text(ui.labels[1], ui.texts[1]);

    for (int row = 0; row < LOOK_VISIBLE; row++) {
        int i = lut.page * LOOK_VISIBLE + row;
        int y = STRIP_Y0 + row * STRIP_STEP;
        int on = (i < total) && (row == lut.cur);
        if (i >= total) {
            place(ui.panels[row], 0, STRIP_X0, y, STRIP_X1 - STRIP_X0, 0);
            place(ui.accents[row], 0, STRIP_X0 + 1, y + 1, 4, 0);
            ui.texts[row + 2][0] = 0;
            place(ui.labels[row + 2], 1, STRIP_X0 + 12, y + 6, STRIP_X1 - STRIP_X0 - 20, 0);
            ui.set_text(ui.labels[row + 2], ui.texts[row + 2]);
            continue;
        }
        place(ui.panels[row], 0, STRIP_X0, y, STRIP_X1 - STRIP_X0, STRIP_CELL_H);
        ui.set_color(ui.panels[row], on ? C_CELL_SEL : C_CELL);
        place(ui.accents[row], 0, STRIP_X0 + 1, y + 1, 4, STRIP_CELL_H - 2);
        ui.set_color(ui.accents[row], on ? C_ACCENT : C_MUTED);
        if (i == 0) {
            lk_snprintf(ui.texts[row + 2], sizeof ui.texts[row + 2], "内置18款");
        } else if (i <= lut.count) {
            lk_snprintf(ui.texts[row + 2], sizeof ui.texts[row + 2], "%s", lut.name[i - 1]);
        } else {
            ui.texts[row + 2][0] = 0;
        }
        /* 滤镜名左对齐：框宽 = 文字宽，左边缘固定在 STRIP_X0 + 12。
         * 不能用「框给满宽度让 label 自己居中」——那会变成居中排。 */
        {
            int tw = text_px(ui.texts[row + 2]) - 6;
            place(ui.labels[row + 2], 1, STRIP_X0 + 12, y + 6, tw, 28);
        }
        ui.set_text(ui.labels[row + 2], ui.texts[row + 2]);
    }

    place(ui.panels[P_STR], 0, STRIP_X0, SLD_Y0 + 4, STRIP_X1 - STRIP_X0, 34);
    ui.set_color(ui.panels[P_STR], C_CELL);
    if (lut.count == 0)
        lk_snprintf(ui.texts[7], sizeof ui.texts[7], "无 .bin");
    else if (g_lut_ok == 0 && g_lut_digest)
        lk_snprintf(ui.texts[7], sizeof ui.texts[7], "已导入 %d 档", g_cat_n);
    else if (g_lut_ok < 0)
        lk_snprintf(ui.texts[7], sizeof ui.texts[7], "失败 %d", g_lut_ok);
    else
        lk_snprintf(ui.texts[7], sizeof ui.texts[7], "共 %d 包", lut.count);
    place(ui.labels[L_STR(0)], 1, STRIP_X0 + 4, SLD_Y0 + 8, 26, 24);
    ui.set_text(ui.labels[L_STR(0)], "<");
    /* 信息行文字：框宽 = 整行宽、框左边缘 = 行左边缘 → 居中即整行居中，
     * 不受两侧 < > 占位影响（符号位置保持不动）。 */
    {
        /* 信息行文字：不用「框宽=整行、靠 label 居中」，那条路已经证明
         * 文字落点不跟框走（框从 150 改到 208，字还在老位置）。
         * 改成自己算：框宽 = 文字宽（text_px 的 +6 余量在这里减掉），
         * 左边缘 = 行中心 - 文字宽/2 → 文字中心精确落在 512。 */
        int sw = text_px(ui.texts[7]) - 6;
        place(ui.labels[L_STR(1)], 1, (STRIP_X0 + STRIP_X1 - sw) / 2,
              SLD_Y0 + 8, sw, 24);
    }
    ui.set_text(ui.labels[L_STR(1)], ui.texts[7]);
    place(ui.labels[L_STR(2)], 1, STRIP_X1 - 30, SLD_Y0 + 8, 26, 24);
    ui.set_text(ui.labels[L_STR(2)], ">");

    draw_footer("刷新", "原片", "导入");
}

static int g_pend_tab = -1, g_pend_btn, g_pend_bar, g_pend_sld, g_pend_row = -1;
static int g_pend_adj = -1;   /* 微调页：row*2 + (0=减,1=加)，-1 无 */
/* 「重置」按下时刻。松开时用它区分单击（只清微调参数）和长按（连档位回原片）。
 * 600 ms 是手感阈值：低于它当作误触长按，高于它才认。 */
static uint32_t g_btn_down_ms;
#define BTN_LONG_MS 600u

/* 分组：ZV（索尼）/ FILM（富士）/ GR（理光），对应 18 档的顺序区间 */
static int g_group;
static const unsigned char GRP_LO[4] = {0, 0, 8, 16};
static const unsigned char GRP_HI[4] = {18, 8, 16, 18};
static const char *const GRP_NAME[4] = {"SD 滤镜包", "ZV 滤镜包", "FILM 滤镜包", "GR 滤镜包"};

/* 导入过 SD 包之后，滤镜页显示包内档；否则回退内置 18 档 + 分组 */
static int grp_count(void)
{
    if (g_cat_n > 0) return g_cat_n;
    return GRP_HI[g_group] - GRP_LO[g_group];
}
static int grp_item(int i)
{
    if (g_cat_n > 0) return i;
    return GRP_LO[g_group] + i;
}

static const char *const TAB_NAME[3] = {"滤镜", "微调", "导入"};

static void draw_chrome(void)
{
    /* 微调页的每行数值标签只在那一页赋值；不在这里清掉的话，
     * 切回滤镜/导入页时每行右侧会残留一个 0。 */
    for (int i = 0; i < ADJ_COUNT; i++)
        ui.set_text(ui.labels[L_ADJ(i)], " ");

    /* ADJ_COUNT == LOOK_VISIBLE（都是 6），三页行数一样，不需要额外藏行。
     * 以后若微调项多过 LOOK_VISIBLE，记得在这里把多出来的行挪走，
     * 否则切到滤镜页/导入页会留下孤立的底板和行名。 */

    /* 底部信息行（< 名字 值 >）只属于滤镜页/导入页。微调页把这一行删了，
     * 由「整行左右二分」代替，所以这里先统一藏掉，需要的页面再画回来。 */
    place(ui.panels[P_STR], 0, 1000, 1000, 1, 1);
    ui.set_color(ui.panels[P_STR], C_CLEAR);
    for (int i = 0; i < 3; i++) {
        place(ui.labels[L_STR(i)], 1, 1000, 1000, 1, 1);
        ui.set_text(ui.labels[L_STR(i)], "");
    }

    /* 左上角状态条：来源 | 当前档名 强度% */
    {
        const char *src = (g_lut_digest == BUILTIN_DIGEST) ? "内置" : "SD";
        const char *nm;
        if (g_sel_slot <= 0) nm = "原片";
        else if (g_sel_slot <= g_cat_n) nm = g_cat_name[g_sel_slot - 1];
        else {
            const char *ln = look_name(g_sel_slot - 1);
            nm = ln ? ln : "原片";
        }
        /* 去掉强度（微调页能看），缩短文字。
         * 框宽 = 估算文字宽 → 居中即左对齐，文字左边缘落在 x=8。 */
        lk_snprintf(ui.texts[10], sizeof ui.texts[10], "%s|%s", src, nm);
        /* 状态条底板跟浮层其它面一样走 UI_ALPHA（半透明），
         * 之前为了排查「文字看不见」临时改成 255，问题定位到 labels 索引冲突后
         * 就该还回来 —— 不透明那块在取景画面上很扎眼。
         * 左侧 4 px 强调条保持 255：它是装饰线，透明了会糊成一片。 */
        /* 提示窗右边缘留 4 px，宽 240 → x 396..636 */
        /* 面板在右侧时提示窗让到左边，避免重叠 */
        int badge_x = (g_panel_dx == 0) ? 4 : (640 - 240 - 4);
        static const unsigned char C_BADGE_BG[4] = { 10, 13, 18, UI_ALPHA };
        static const unsigned char C_BADGE_ACC[4] = { 234, 106, 28, 255 };
        dbg_mark('Z');
        /* 提示窗：原来贴左上角 (0,16)，面板搬到左侧后挪到右上 (396,16)。 */
        place(ui.panels[P_BADGE], 0, badge_x, 16, 240, 38);
        ui.set_color(ui.panels[P_BADGE], C_BADGE_BG);
        place(ui.panels[P_BADGE_ACC], 0, badge_x + 1, 17, 4, 36);
        ui.set_color(ui.panels[P_BADGE_ACC], C_BADGE_ACC);
        {
            int bw = text_px(ui.texts[10]);
            if (bw > 228) bw = 228;
            place(ui.labels[L_BADGE], 1, badge_x + 8, 20, bw, 28);
        }
        ui.set_text(ui.labels[L_BADGE], ui.texts[10]);
        dbg_mark('z');
    }

    place(ui.background, 0, PANEL_X0, PANEL_Y0, PANEL_W, PANEL_H);
    ui.set_color(ui.background, C_BG);
    place(ui.card_border, 0, PANEL_X0, PANEL_Y0, 2, PANEL_H);
    ui.set_color(ui.card_border, C_BORDER);
    for (int i = 0; i < 3; i++) {
        int x = TAB_X0 + i * (TAB_W + TAB_GAP);
        int tw = text_px(TAB_NAME[i]);
        if (tw > TAB_W - 8) tw = TAB_W - 8;
        place(ui.panels[P_TAB(i)], 0, x, TAB_Y0, TAB_W, TAB_H);
        ui.set_color(ui.panels[P_TAB(i)], i == g_tab ? C_CELL_SEL : C_CELL);
        place(ui.labels[L_TAB(i)], 1, x + 4, TAB_Y0 + 3, tw, 22);
        ui.set_text(ui.labels[L_TAB(i)], TAB_NAME[i]);
    }
}

/* 把一段文字精确居中到 cx：框宽 = 文字宽（text_px 的 +6 余量在这里减掉），
 * 左边缘 = cx - 文字宽/2。
 * 不用「框宽给满、靠 label 自己居中」——那条路在信息行已经证明不成立
 * （框从 150 改到 208，字还在老位置）。 */
static void center_label(void *lbl, int cx, int y, const char *s)
{
    int w = text_px(s) - 6;
    place(lbl, 1, cx - w / 2, y, w, 24);
    ui.set_text(lbl, s);
}

/* b3 == 0 → 只画两个按钮，且左右各占一半（408..510 / 514..616）。
 * 滤镜页和微调页的「应用」其实是多余的：调参在点的那一刻就 lay_apply 下发了，
 * 再按一次只是重发同一个字。导入页的第三个按钮不一样，它真的执行 lut_import，
 * 所以那一页仍然画三个。 */
static void draw_footer(const char *b1, const char *b2, const char *b3)
{
    int btn_lab = 2 + ADJ_COUNT;
    int two = (b3 == 0);
    int mid = (STRIP_X0 + STRIP_X1) / 2;      /* 512 */
    int ax0 = BTN_PREV_X0;                    /* 408 */
    int ax1 = two ? mid - 2 : BTN_PREV_X1;
    int bx0 = two ? mid + 2 : BTN_NEXT_X0;
    int bx1 = two ? STRIP_X1 : BTN_NEXT_X1;

    place(ui.panels[P_BTN(0)], 0, ax0, BTN_PREV_Y0, ax1 - ax0, BTN_PREV_Y1 - BTN_PREV_Y0);
    ui.set_color(ui.panels[P_BTN(0)], C_CELL);
    center_label(ui.labels[btn_lab + 0], (ax0 + ax1) / 2, BTN_PREV_Y0 + 8, b1);

    place(ui.panels[P_BTN(1)], 0, bx0, BTN_NEXT_Y0, bx1 - bx0, BTN_NEXT_Y1 - BTN_NEXT_Y0);
    ui.set_color(ui.panels[P_BTN(1)], C_CELL);
    center_label(ui.labels[btn_lab + 1], (bx0 + bx1) / 2, BTN_NEXT_Y0 + 8, b2);

    if (two) {                                /* 第三个按钮彻底挪走 */
        place(ui.panels[P_BTN(2)], 0, 1000, 1000, 1, 1);
        ui.set_color(ui.panels[P_BTN(2)], C_CLEAR);
        place(ui.labels[btn_lab + 2], 1, 1000, 1000, 1, 1);
        ui.set_text(ui.labels[btn_lab + 2], "");
        return;
    }
    place(ui.panels[P_BTN(2)], 0, BTN_EXIT_X0, BTN_EXIT_Y0,
          BTN_EXIT_X1 - BTN_EXIT_X0, BTN_EXIT_Y1 - BTN_EXIT_Y0);
    /* 第三个按钮不再用「选中」色：它和左边「刷新」是并列的动作，
     * 高亮会让人误以为它才是默认操作。统一成普通按钮色。 */
    ui.set_color(ui.panels[P_BTN(2)], C_CELL);
    center_label(ui.labels[btn_lab + 2], (BTN_EXIT_X0 + BTN_EXIT_X1) / 2,
                 BTN_EXIT_Y0 + 8, b3);
}

/* 页签命中区比绘制区大一圈 —— 参考项目用的是 y[54,88)、x[404,476/548/622)，
 * 而我们绘制在 y[56,84)。实测点 y=56 这种边缘位置会落空，所以按参考项目放宽。 */
static int hit_tab(int x, int y)
{
    if (y < TAB_Y0 - 8 || y >= TAB_Y0 + TAB_H + 8) return -1;   /* 48..92 */
    /* 相对 TAB_X0 推导，面板整体挪动时自动跟随（原来写死 404/476/477/548/549/622） */
    if (x >= TAB_X0 - 4 && x < TAB_X0 + 68) return 0;
    if (x >= TAB_X0 + 69 && x < TAB_X0 + 140) return 1;
    if (x >= TAB_X0 + 141 && x < TAB_X0 + 214) return 2;
    return -1;
}

static int hit_bar(int x, int y)
{
    if (x < BAR_X0 - 6 || x >= BAR_X1 + 8) return 0;
    if (y < BAR_Y0 || y >= BAR_Y1) return 0;
    return (y < (BAR_Y0 + BAR_Y1) / 2) ? 1 : 2;   /* 1=上一页 2=下一页 */
}

static void look_off(void)
{
    set_slot(0);
    ui.menu.sel = 0;
    a7c_look_dbg_v1[3] = 0;
    int rc = lay_apply(0, adj_pack());
    a7c_look_dbg_v1[rc ? 7 : 6]++;
    dbg_mark('Z');
    draw();
}

static int hit_btn(int x, int y)
{
    if (y < BTN_PREV_Y0 - 4 || y >= BTN_EXIT_Y1 + 4) return 0;
    if (x >= BTN_EXIT_X0 && x < BTN_EXIT_X1) return 3;
    if (x >= BTN_NEXT_X0 && x < BTN_NEXT_X1) return 2;
    if (x >= BTN_PREV_X0 && x < BTN_PREV_X1) return 1;
    return 0;
}

static int hit_row(int x, int y)
{
    if (x < STRIP_X0 - 12 || x >= STRIP_X1 + 6) return -1;
    if (y < STRIP_Y0 || y >= STRIP_Y0 + LOOK_VISIBLE * STRIP_STEP) return -1;
    int row = (y - STRIP_Y0) / STRIP_STEP;
    if ((y - STRIP_Y0) % STRIP_STEP >= STRIP_CELL_H) return -1;
    return row;
}

static void look_pick_row(int row)
{
    int i = ui.menu.page * LOOK_VISIBLE + row;
    if (i < 0 || i >= grp_count()) { dbg_mark('o'); return; }
    int idx = grp_item(i);
    if (idx >= 0 && idx < grp_count()) {
        ui.menu.sel = idx + 1;
        set_slot(ui.menu.sel);
        a7c_look_dbg_v1[3] = (uint32_t)g_sel_slot;
        int rc = lay_apply(g_sel_slot, adj_pack());
        a7c_look_dbg_v1[rc ? 7 : 6]++;
        dbg_mark('K');
    }
    draw();
}

/* 点行 = 高亮（不立刻灌，避免误触）；再点已高亮的行 = 直接导入 */
static void lut_pick_row(int row)
{
    int i = lut.page * LOOK_VISIBLE + row;
    if (i > lut.count) return;
    if (row == lut.cur) {
        int rc = lut_import(i);
        a7c_look_dbg_v1[rc ? 7 : 6]++;
        dbg_mark('K');
        if (rc == 0) g_tab = 0;       /* 成功就跳回滤镜页看效果 */
    } else {
        lut.cur = row;
        g_lut_ok = 1;                 /* 清掉上次结果提示 */
    }
    draw();
}

static void draw_look_page(void)
{
    draw_chrome();

    const struct look_menu *m = &ui.menu;
    int top = m->page * LOOK_VISIBLE;
    int cur = m->sel > 0 ? m->sel - 1 : 99;
    int pages = (grp_count() + LOOK_VISIBLE - 1) / LOOK_VISIBLE;
    if (pages < 1) pages = 1;

    lk_snprintf(ui.texts[0], sizeof ui.texts[0], "%s",
                g_cat_n > 0 ? "SD 滤镜包" : GRP_NAME[g_group]);
    place(ui.labels[0], 1, TAB_X0, 26, text_px(ui.texts[0]), 24);
    ui.set_text(ui.labels[0], ui.texts[0]);
    lk_snprintf(ui.texts[1], sizeof ui.texts[1], "%02d/%02d", m->page + 1, pages);
    place(ui.labels[1], 1, STRIP_X1 - 56, 26, 56, 24);
    ui.set_text(ui.labels[1], ui.texts[1]);

    for (int row = 0; row < LOOK_VISIBLE; row++) {
        int index = (top + row < grp_count()) ? grp_item(top + row) : -1;
        int y = STRIP_Y0 + row * STRIP_STEP;
        int pressed = (m->selected == row);
        int is_cur = (index >= 0 && index == cur);
        if (index < 0) {
            /* 超出实际档数的行：面板收到 0 高，视觉上不出现，避免误点 */
            place(ui.panels[row], 0, STRIP_X0, y, STRIP_X1 - STRIP_X0, 0);
            place(ui.accents[row], 0, STRIP_X0 + 1, y + 1, 4, 0);
            ui.texts[row + 2][0] = 0;
            place(ui.labels[row + 2], 1, STRIP_X0 + 12, y + 6, STRIP_X1 - STRIP_X0 - 20, 0);
            ui.set_text(ui.labels[row + 2], ui.texts[row + 2]);
            continue;
        }
        place(ui.panels[row], 0, STRIP_X0, y, STRIP_X1 - STRIP_X0, STRIP_CELL_H);
        ui.set_color(ui.panels[row], pressed ? C_CELL_PRESSED : (is_cur ? C_CELL_SEL : C_CELL));
        place(ui.accents[row], 0, STRIP_X0 + 1, y + 1, 4, STRIP_CELL_H - 2);
        ui.set_color(ui.accents[row], is_cur ? C_ACCENT : C_MUTED);
        strip_text(ui.texts[row + 2], sizeof ui.texts[row + 2], index);
        /* 滤镜名左对齐：框宽 = 文字宽，左边缘固定在 STRIP_X0 + 12 */
        /* 框宽 = 文字宽 - 6：text_px 自带 +6 余量，居中时看不出，
         * 但右对齐文字 + 左对齐定位时这 6px 会直接体现成「整体偏右一格」。 */
        /* 全角字符实际渲染约 21px（text_px 按 22 估），中文名会累计偏右，
         * 所以每个全角字再减 1px。ASCII 名不受影响。 */
        place(ui.labels[row + 2], 1, STRIP_X0 + 12, y + 6,
              text_px(ui.texts[row + 2]) - 6, 28);
        ui.set_text(ui.labels[row + 2], ui.texts[row + 2]);
    }

    /* 信息行 = 翻页行：- 01/04 + */
    int gpages = (grp_count() + LOOK_VISIBLE - 1) / LOOK_VISIBLE;
    if (gpages < 1) gpages = 1;
    place(ui.panels[P_STR], 0, STRIP_X0, SLD_Y0 + 4, STRIP_X1 - STRIP_X0, 34);
    ui.set_color(ui.panels[P_STR], C_CELL);
    place(ui.labels[L_STR(0)], 1, SLD_MINUS_X0 + 4, SLD_Y0 + 8, 22, 24);
    ui.set_text(ui.labels[L_STR(0)], "<");
    lk_snprintf(ui.texts[7], sizeof ui.texts[7], "%02d / %02d", m->page + 1, gpages);
    /* 信息行文字：框宽 = 整行宽、框左边缘 = 行左边缘 → 居中即整行居中，
     * 不受两侧 < > 占位影响（符号位置保持不动）。 */
    {
        /* 信息行文字：不用「框宽=整行、靠 label 居中」，那条路已经证明
         * 文字落点不跟框走（框从 150 改到 208，字还在老位置）。
         * 改成自己算：框宽 = 文字宽（text_px 的 +6 余量在这里减掉），
         * 左边缘 = 行中心 - 文字宽/2 → 文字中心精确落在 512。 */
        int sw = text_px(ui.texts[7]) - 6;
        place(ui.labels[L_STR(1)], 1, (STRIP_X0 + STRIP_X1 - sw) / 2,
              SLD_Y0 + 8, sw, 24);
    }
    ui.set_text(ui.labels[L_STR(1)], ui.texts[7]);
    place(ui.labels[L_STR(2)], 1, SLD_PLUS_X1 - 32, SLD_Y0 + 8, 22, 24);
    ui.set_text(ui.labels[L_STR(2)], ">");

    draw_footer("重置", "原片", "应用");
}

static void draw_adj_page(void)
{
    draw_chrome();
    lk_snprintf(ui.texts[0], sizeof ui.texts[0], "微调");
    place(ui.labels[0], 1, TAB_X0, 26, text_px(ui.texts[0]), 24);
    ui.set_text(ui.labels[0], ui.texts[0]);
    lk_snprintf(ui.texts[1], sizeof ui.texts[1], "%02d/%02d",
                adj.sel + 1, ADJ_COUNT);
    place(ui.labels[1], 1, STRIP_X1 - 56, 26, 56, 24);
    ui.set_text(ui.labels[1], ui.texts[1]);

    /* 7 行整行左右二分：不再有底部的「< 名字 值 >」信息行，
     * 也不画 ± 小按钮 —— 行本身就是热区，左半减、右半加。 */
    for (int row = 0; row < ADJ_COUNT; row++) {
        int y = STRIP_Y0 + row * STRIP_STEP;
        int on = (adj.sel == row);
        place(ui.panels[row], 0, STRIP_X0, y, STRIP_X1 - STRIP_X0, STRIP_CELL_H);
        ui.set_color(ui.panels[row], on ? C_CELL_SEL : C_CELL);
        place(ui.accents[row], 0, STRIP_X0, y, 3, STRIP_CELL_H);
        ui.set_color(ui.accents[row], on ? C_ACCENT : C_MUTED);
        lk_snprintf(ui.texts[row + 2], sizeof ui.texts[row + 2], "%s", adj_names[row]);
        {
            int nw = text_px(ui.texts[row + 2]);
            if (nw > 110) nw = 110;
            place(ui.labels[row + 2], 1, STRIP_X0 + 8, y + 8, nw, 24);
        }
        ui.set_text(ui.labels[row + 2], ui.texts[row + 2]);
        /* 值缓冲用 texts[9]：行名占 texts[2..8]，第 7 行正好是 texts[8]，
         * 共用一个缓冲虽然靠 set_text 的拷贝语义也能对，但太脆。 */
        lk_snprintf(ui.texts[9], sizeof ui.texts[9], "%d", adj.v[row]);
        place(ui.labels[L_ADJ(row)], 1, STRIP_X1 - 40, y + 8, 34, 24);
        ui.set_text(ui.labels[L_ADJ(row)], ui.texts[9]);
    }

    draw_footer("重置", "原片", "应用");
}

static void draw(void)
{
    if (g_tab == 1) { draw_adj_page(); return; }
    if (g_tab == 2) { draw_lut(); return; }
    draw_look_page();
}

/* ---- 左下角「三横线」按钮：代替长按 MENU 呼出音效菜单 ----
 * 常驻在 ticker 图层（该图层一直 active），浮层或音效菜单打开时自动让位。
 * 音效菜单由 menusfx 自己画，两个模块之间用一个固定地址 + 一个请求文件通信：
 *   点按钮 → 写 /tmp/jiritsu/menu_open → menusfx 轮询到就打开自己的菜单
 *   menusfx 打开/关闭时把 0x0780DC72 置 1/0 → 本按钮据此隐藏/显示
 * 该地址在 libObj 的 .bss 尾部（基址固定 0x063BD000），两个模块都看得到。 */
/* 位置：贴边的地方触摸面板不响应（实测左下角 12,412 点不动），
 * 往右上挪到 (72,352)，仍在左下象限但不贴边。 */
#define HAMB_X 72
#define HAMB_Y 380
#define HAMB_W 48
#define HAMB_H 48
/* 两个模块在同一进程里，直接用固定地址通信，**不走文件**：
 * 渲染线程里做 open/write 有看门狗风险（实测第二次触摸会卡死）。
 *   0xDC72 = 音效菜单是否打开（menusfx 写，本模块读）
 *   0xDC73 = 「请打开音效菜单」请求（本模块写 1，menusfx 清 0） */
#define MENU_OPEN_FLAG (*(volatile unsigned char *)(uintptr_t)0x0780DC72u)
#define MENU_REQ_FLAG  (*(volatile unsigned char *)(uintptr_t)0x0780DC73u)

static void menu_open_request(void)
{
    MENU_REQ_FLAG = 1u;
}

/* on=1 摆回左下角，on=0 挪到屏幕外（不 active 会连带影响别的层，所以用挪走） */
static void hamb_layout(int on)
{
    int x = on ? HAMB_X : 1000;
    int y = on ? HAMB_Y : 1000;
    if (!ui.hamb_bg) return;
    place(ui.hamb_bg, 0, x, y, on ? HAMB_W : 1, on ? HAMB_H : 1);
    for (int i = 0; i < 3; i++) {
        if (!ui.hamb_bar[i]) continue;
        place(ui.hamb_bar[i], 0, x + 10, y + 14 + i * 8, on ? 28 : 1, on ? 3 : 1);
    }
}

/* ---- 「是不是取景界面」 ----
 * 直接调固件自己的静态 getter（反汇编确认没有 this，dlsym 拿到就能调）：
 *   getMenuExistenceStatus()  菜单是否打开
 *   getPbExistenceStatus()    是否在回放
 *   getSpecialModeStatus()    特殊模式
 * 不猜模块基址、不用偏移 —— 按偏移算会因为固件 build 不同而失败。 */
typedef int (*menu_stat_fn)(void);
static menu_stat_fn g_menu_stat, g_pb_stat, g_sp_stat;
static menu_stat_fn g_rec_stat;      /* CmnRecUtil::getMovRecSts() 录制状态枚举 */
static menu_stat_fn g_fn_stat;       /* getFnMenuExistenceStatus() Fn 菜单是否打开 */
typedef int (*osal_alloc_fn)(unsigned int qid, void **msg, int size, int tmo);
typedef int (*osal_send_fn)(unsigned int qid, void *msg, int size);
static osal_alloc_fn g_osal_alloc;
static osal_send_fn  g_osal_send;
static menu_stat_fn g_run_stat;      /* CmnForUseMultipleViewStatus::getMovieRunningStatus() */
static menu_stat_fn g_dir_stat;      /* CmnForUseMultipleViewStatus::getDirectRecStatus() */
static menu_stat_fn g_mode_stat;     /* CmnForUseMultipleViewStatus::getMovieModeStatus() */

static void resolve_vu(void)
{
    if (!g_dlsym) return;
    if (!g_menu_stat)
        g_menu_stat = (menu_stat_fn)g_dlsym((void *)0,
            "_ZN27CmnForUseMultipleViewStatus22getMenuExistenceStatusEv");
    if (!g_pb_stat)
        g_pb_stat = (menu_stat_fn)g_dlsym((void *)0,
            "_ZN27CmnForUseMultipleViewStatus20getPbExistenceStatusEv");
    if (!g_sp_stat)
        g_sp_stat = (menu_stat_fn)g_dlsym((void *)0,
            "_ZN27CmnForUseMultipleViewStatus20getSpecialModeStatusEv");
    if (!g_rec_stat)
        g_rec_stat = (menu_stat_fn)g_dlsym((void *)0,
            "_ZN10CmnRecUtil12getMovRecStsEv");
    if (!g_fn_stat)
        g_fn_stat = (menu_stat_fn)g_dlsym((void *)0,
            "_ZN27CmnForUseMultipleViewStatus24getFnMenuExistenceStatusEv");
    if (!g_osal_alloc)
        g_osal_alloc = (osal_alloc_fn)g_dlsym((void *)0, "osal_valloc_msg_wait");
    if (!g_osal_send)
        g_osal_send = (osal_send_fn)g_dlsym((void *)0, "osal_snd_msg");
    if (!g_run_stat)
        g_run_stat = (menu_stat_fn)g_dlsym((void *)0,
            "_ZN27CmnForUseMultipleViewStatus21getMovieRunningStatusEv");
    if (!g_dir_stat)
        g_dir_stat = (menu_stat_fn)g_dlsym((void *)0,
            "_ZN27CmnForUseMultipleViewStatus18getDirectRecStatusEv");
    if (!g_mode_stat)
        g_mode_stat = (menu_stat_fn)g_dlsym((void *)0,
            "_ZN27CmnForUseMultipleViewStatus18getMovieModeStatusEv");
}

/* USB 连着时屏幕是「USB 连接」页，那几个 getter 都不变，
 * 只能看 UDC 状态：接上 PC 时 /sys/class/udc/dwc3.0/state = "configured"。
 * 每 500ms 读一次（只读，不写盘）。 */
static int usb_attached(void)
{
    static unsigned last;
    static int cached;
    unsigned now = now_ms();
    char b[16];
    long fd, n;
    if ((unsigned)(now - last) < 500u) return cached;
    last = now;
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)"/sys/class/udc/dwc3.0/state", 0u, 0u);
    if (fd < 0) { cached = 0; return 0; }
    n = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)b, 15u);
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    if (n <= 0) { cached = 0; return 0; }
    cached = (b[0] == 'c');            /* configured */
    return cached;
}

/* ============ 对焦包围探针：指令文件驱动的按键注入 ============
 * 相机侧只投一个键事件，时序由 PC 端控制（写 /tmp/jiritsu/kcmd 后等几十毫秒），
 * 这样渲染线程里不做阻塞等待，也不用每改一次时序就重启。
 * 队列 QID_MAIN=0x007a0020，消息 16 字节 {key, 0, status, ex_info}
 * GOT（2.03）：osal_valloc_msg_wait +0x013d4df0、osal_snd_msg +0x013d5554
 * 指令：a=S1按 b=S2按 c=S2抬 d=S1抬 e=对焦近(-5)按 f=抬 g=对焦远(+5)按 h=抬 */
#define QID_MAIN    0x007a0020u
#define GOT_VALLOC_ 0x013d4df0u
#define GOT_SND_    0x013d5554u
#define KCMD        "/tmp/jiritsu/kcmd"
#define KLOG        "/tmp/jiritsu/keys.txt"

static void klog(const char *t, long v)
{
    char b[64];
    int n = (int)lk_snprintf(b, sizeof b, "%s %d\n", t, (int)v);
    long fd = sys3(SYS_open, (uint32_t)(uintptr_t)KLOG, 0x441u, 0644u);
    if (fd >= 0) {
        sys3(SYS_write, (uint32_t)fd, (uint32_t)(uintptr_t)b, (uint32_t)n);
        sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    }
}

/* /proc/self/maps 很大（几十个库），libObj 排在很后面 → 必须流式逐块扫，
 * 不能只读前 8 KB（第一版就是这么错的，一直返回 0）。 */
static unsigned libobj_base(void)
{
    static char mb[4096];
    long fd, have = 0;
    unsigned found = 0;
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)"/proc/self/maps", 0u, 0u);
    if (fd < 0) return 0;
    for (;;) {
        long r = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)(mb + have),
                      (uint32_t)(sizeof mb - 1 - have));
        long i;
        if (r > 0) have += r;
        mb[have] = 0;
        for (i = 0; i + 10 < have; i++) {
            if (mb[i] == 'l' && mb[i+1] == 'i' && mb[i+2] == 'b' &&
                mb[i+3] == 'O' && mb[i+4] == 'b' && mb[i+5] == 'j' &&
                mb[i+6] == '.' && mb[i+7] == 's' && mb[i+8] == 'o') {
                long k = i; unsigned v = 0;
                while (k > 0 && mb[k-1] != '\n') k--;
                for (; k < i; k++) {
                    int c = mb[k];
                    if (c >= '0' && c <= '9') v = v * 16u + (unsigned)(c - '0');
                    else if (c >= 'a' && c <= 'f') v = v * 16u + (unsigned)(c - 'a' + 10);
                    else break;
                }
                found = v;
                break;
            }
        }
        if (found || r <= 0) break;
        /* 保留最后一行（可能被切断），其余丢弃 */
        for (i = have - 1; i > 0 && mb[i] != '\n'; i--) ;
        if (i > 0) {
            long n = have - (i + 1), q;
            for (q = 0; q < n; q++) mb[q] = mb[i + 1 + q];
            have = n;
        } else {
            have = 0;
        }
    }
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    return found;
}

static void key_probe(void)
{
    static unsigned last, alive;
    static unsigned base;
    unsigned now = now_ms();
    char c;
    long fd, n;
    uint32_t key = 0, st = 0, ex = 0;
    int rc;

    if (!alive) { alive = 1u; klog("alive", (long)now); }
    if ((unsigned)(now - last) < 100u) return;
    last = now;

    fd = sys3(SYS_open, (uint32_t)(uintptr_t)KCMD, 0u, 0u);
    if (fd < 0) return;
    n = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)&c, 1u);
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    if (n != 1) return;

    /* vfat 上 O_TRUNC 不生效（实测同一条指令被执行 36 次），改成读完就 unlink，每条指令必然只执行一次。 */
    sys3(SYS_unlink, (uint32_t)(uintptr_t)KCMD, 0u, 0u);

    if (c == 'a') { key = 0x1A00000Du; st = 1u; }
    else if (c == 'b') { key = 0x1A00000Eu; st = 1u; }
    else if (c == 'c') { key = 0x1A00000Eu; st = 0u; }
    else if (c == 'd') { key = 0x1A00000Du; st = 0u; }
    else if (c == 'e') { key = 0x1A000025u; st = 1u; ex = (uint32_t)-5; }
    else if (c == 'f') { key = 0x1A000025u; st = 0u; ex = (uint32_t)-5; }
    else if (c == 'g') { key = 0x1A000025u; st = 1u; ex = 5u; }
    else if (c == 'h') { key = 0x1A000025u; st = 0u; ex = 5u; }
    else if (c == 'i') { key = 0x1A000025u; st = 1u; ex = (uint32_t)-7; }
    else if (c == 'j') { key = 0x1A000025u; st = 0u; ex = (uint32_t)-7; }
    else if (c == 'k') { key = 0x1A000025u; st = 1u; ex = 7u; }
    else if (c == 'l') { key = 0x1A000025u; st = 0u; ex = 7u; }
    else { return; }

    if (!base) base = libobj_base();
    if (!base) { klog("no libobj", 0); return; }
    {
        int (*valloc)(uint32_t, void **, uint32_t, uint32_t) =
            *(int (**)(uint32_t, void **, uint32_t, uint32_t))(uintptr_t)(base + GOT_VALLOC_);
        int (*snd)(uint32_t, void *) =
            *(int (**)(uint32_t, void *))(uintptr_t)(base + GOT_SND_);
        void *msg = 0;
        if (!valloc || !snd) { klog("no sym", (long)base); return; }
        rc = valloc(QID_MAIN, &msg, 16u, 1u);
        if (rc != 0 || !msg) { klog("valloc rc", rc); return; }
        ((uint32_t *)msg)[0] = key;
        ((uint32_t *)msg)[1] = 0u;
        ((uint32_t *)msg)[2] = st;
        ((uint32_t *)msg)[3] = ex;
        __asm__ volatile("dsb" ::: "memory");
        rc = snd(QID_MAIN, msg);
        klog("snd rc", rc);
    }
}

/* ============ 对焦包围（固定延时版） ============
 * 触发：写 /tmp/jiritsu/bkt 内容 "N,L,shotMs,settleMs"（读完即 unlink）
 *       N=张数 L=步进档(1..7，正=向远) shotMs=拍照后等待 settleMs=步进后等待
 * 流程：S2按下→30ms→S2抬起→shotMs→对焦按下→30ms→对焦抬起→settleMs→下一张
 * 运行期间不需要 USB：全部由 tick 驱动，拔线也照跑。
 * 日志：/tmp/jiritsu/bkt.log（每张一行，结束时写 END）
 *
 * 为什么要固定延时：实测相机忙时会丢掉对焦事件，且插 USB 进入服务模式后
 * 对焦直接停摆。这里靠"拍完等够时间"来降低丢失概率；如果实测台阶不均，
 * 再改钩 0x202D0006 用拍摄完成事件做同步。 */
static volatile int g_usb_type;   /* 后面 usb_probe 里定义，这里先声明 */
#define BKT_FILE "/tmp/jiritsu/bkt"
/* äºä»¶è¾å©ï¼å®ä¹å¨åé¢çè§å¯é©åéï¼ */

#define BKT_LOG  "/tmp/jiritsu/bkt.log"

static struct {
    int on;
    int n, total;
    int step;          /* 1..7 */
    unsigned shot_ms, settle_ms, delay;
    unsigned t;        /* 下一动作的时间点 */
    int phase;         /* 0=发拍照 1=抬起 2=步进按下 3=步进抬起 9=结束 */
} g_bkt;

static void bkt_log(const char *t, int a, int b)
{
    char buf[64];
    int n = (int)lk_snprintf(buf, sizeof buf, "%s %d %d\n", t, a, b);
    long fd = sys3(SYS_open, (uint32_t)(uintptr_t)BKT_LOG, 0x441u, 0644u);
    if (fd >= 0) {
        sys3(SYS_write, (uint32_t)fd, (uint32_t)(uintptr_t)buf, (uint32_t)n);
        sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    }
}

/* 投一个键事件：key/st/ex，成功返回 0 */
static int send_key(uint32_t key, uint32_t st, uint32_t ex)
{
    static unsigned base;
    int (*valloc)(uint32_t, void **, uint32_t, uint32_t);
    int (*snd)(uint32_t, void *);
    void *msg = 0;
    int rc;
    if (!base) base = libobj_base();
    if (!base) return -1;
    valloc = *(int (**)(uint32_t, void **, uint32_t, uint32_t))(uintptr_t)(base + GOT_VALLOC_);
    snd = *(int (**)(uint32_t, void *))(uintptr_t)(base + GOT_SND_);
    if (!valloc || !snd) return -2;
    rc = valloc(QID_MAIN, &msg, 16u, 1u);
    if (rc != 0 || !msg) return -3;
    ((uint32_t *)msg)[0] = key;
    ((uint32_t *)msg)[1] = 0u;
    ((uint32_t *)msg)[2] = st;
    ((uint32_t *)msg)[3] = ex;
    __asm__ volatile("dsb" ::: "memory");
    return snd(QID_MAIN, msg);
}

/* 解析 "N,L,shot,settle" → 填 g_bkt；成功返回 1 */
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
    g_bkt.delay = (k >= 5 && v[4] >= 0) ? (unsigned)v[4] : 0u;
    if (v[0] < 1 || v[0] > 40) return 0;
    if (v[1] < 1 || v[1] > 7) return 0;
    if (v[2] < 200 || v[3] < 100) return 0;
    g_bkt.total = v[0];
    g_bkt.step = v[1];
    g_bkt.shot_ms = (unsigned)v[2];
    g_bkt.settle_ms = (unsigned)v[3];
    return 1;
}

static void bkt_poll(unsigned now)
{
    long fd, n;
    char buf[32];

    if (!g_bkt.on) {
        fd = sys3(SYS_open, (uint32_t)(uintptr_t)BKT_FILE, 0u, 0u);
        if (fd < 0) return;
        n = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)buf, 31u);
        sys3(SYS_close, (uint32_t)fd, 0u, 0u);
        if (n <= 0) return;
        sys3(SYS_unlink, (uint32_t)(uintptr_t)BKT_FILE, 0u, 0u);
        buf[n] = 0;
        if (!bkt_parse(buf)) { bkt_log("badparam", (int)n, 0); return; }
        g_bkt.on = 1;
        g_bkt.n = 0;
        g_bkt.phase = 0;
        g_bkt.t = now + (g_bkt.delay ? g_bkt.delay
                                       : ((g_usb_type == 1) ? 8000u : 3000u));   /* USB 在线时留 8 秒给人拔线，离线时 3 秒倒计时（给人端稳相机） */
        bkt_log("start", g_bkt.total, g_bkt.step);
        return;
    }

    if ((int)(now - g_bkt.t) < 0) return;      /* 还没到时间 */

    switch (g_bkt.phase) {
    case 0:                                    /* 全按：拍照（S2 单独就够，加 S1 反而被吞） */
        send_key(0x1A00000Eu, 1u, 0u);
        g_bkt.t = now + 80u;
        g_bkt.phase = 1;
        break;
    case 1:                                    /* 全按抬起 */
        send_key(0x1A00000Eu, 0u, 0u);
        g_bkt.n++;
        bkt_log("shot", g_bkt.n, g_bkt.total);
        g_bkt.phase = (g_bkt.n >= g_bkt.total) ? 9 : 2;
        if (g_bkt.phase == 9) { bkt_log("END", g_bkt.n, 0); break; }
        g_bkt.t = now + g_bkt.shot_ms;   /* A 方案：固定延时 */
        break;
    case 2:                                    /* 步进按下（正=向远） */
        send_key(0x1A000025u, 1u, (uint32_t)g_bkt.step);
        g_bkt.t = now + 80u;
        g_bkt.phase = 3;
        break;
    case 3:                                    /* 步进抬起 → 拍下一张 */
        send_key(0x1A000025u, 0u, (uint32_t)g_bkt.step);
        g_bkt.t = now + g_bkt.settle_ms;
        g_bkt.phase = 0;
        break;
    default:
        g_bkt.on = 0;
        break;
    }
}
/* ---- 屏幕姿势 → 面板换边 ----
 * 实测结论（2026-12-07 凌晨）：
 *   - ViewBaseProduct::isPanelFlipped() / CmnViewFocus::isPanelRotated()
 *     都是**界面状态**判断，自拍位照样返回 0，不能用。
 *   - CmnPanelCommonPattern::getPanelDisplayPattern() 的 7/6 才是真的跟着
 *     屏幕开合变（panel.txt 里 7↔6 稳定交替）。
 * 固件只区分两态，三态（贴机身/翻出/自拍）拿不到。 */
typedef void *(*panel_inst_fn)(void);
typedef int (*panel_pat_fn)(void *);
static panel_inst_fn g_panel_inst;
static panel_pat_fn g_panel_pat;
static int g_panel_state = -1;

static void panel_probe(void)
{
    static unsigned last;
    unsigned now = now_ms();
    void *inst;
    int v, dx;
    if ((unsigned)(now - last) < 200u) return;
    last = now;
    if (!g_panel_pat) {
        if (!g_dlsym) return;
        g_panel_inst = (panel_inst_fn)g_dlsym((void *)0,
            "_ZN21CmnPanelCommonPattern11getInstanceEv");
        g_panel_pat = (panel_pat_fn)g_dlsym((void *)0,
            "_ZN21CmnPanelCommonPattern22getPanelDisplayPatternEv");
        if (!g_panel_pat) return;
    }
    inst = g_panel_inst ? g_panel_inst() : 0;
    if (!inst) return;
    v = g_panel_pat(inst);
    dx = (v == 6) ? 0 : -388;          /* 6（当前姿势）→ 右；7 → 左 */
    if (dx != g_panel_dx) {
        g_panel_dx = dx;
        if (ui.menu.visible) draw();
    }
    if (v != g_panel_state) {
        char b[40];
        int n = (int)lk_snprintf(b, sizeof b, "pat=%d dx=%d\n", v, dx);

        long fd = sys3(SYS_open, (uint32_t)(uintptr_t)"/tmp/jiritsu/panel2.txt", 0x441u, 0644u);
        g_panel_state = v;
        if (fd >= 0) {
            sys3(SYS_write, (uint32_t)fd, (uint32_t)(uintptr_t)b, (uint32_t)n);
            sys3(SYS_close, (uint32_t)fd, 0u, 0u);
        }
    }
}

/* ---- USB 供电类型（用来判断是否在 USB 画面）----
 * CmnViewModelWrpUsbPowerSupplyType::getUsbPowerSupplyType() 读 prop 0x84，
 * 是实时属性查询（不像 /sys/class/udc 会卡在 configured）。无参可调。 */
typedef int (*usb_type_fn)(void);
static usb_type_fn g_usb_type_fn;
static volatile int g_usb_type = -1;

static void usb_probe(void)
{
    static unsigned last;
    unsigned now = now_ms();
    int v;
    if ((unsigned)(now - last) < 1000u) return;
    last = now;
    if (!g_usb_type_fn) {
        if (!g_dlsym) return;
        g_usb_type_fn = (usb_type_fn)g_dlsym((void *)0,
            "_ZN33CmnViewModelWrpUsbPowerSupplyType21getUsbPowerSupplyTypeEv");
        if (!g_usb_type_fn) return;
    }
    v = g_usb_type_fn();
    if (v != g_usb_type) {
        char b[32];
        int n = (int)lk_snprintf(b, sizeof b, "usb=%d\n", v);
        long fd = sys3(SYS_open, (uint32_t)(uintptr_t)"/tmp/jiritsu/usb.txt", 0x441u, 0644u);
        g_usb_type = v;
        if (fd >= 0) {
            sys3(SYS_write, (uint32_t)fd, (uint32_t)(uintptr_t)b, (uint32_t)n);
            sys3(SYS_close, (uint32_t)fd, 0u, 0u);
        }
    }
}

static int in_live_view(void)
{
    int m, p, sp;
    if (!g_menu_stat) return 1;
    /* USB 判据：getUsbPowerSupplyType() 实时属性（实测 0=插着 1=拔掉）。
     * 不用 /sys/class/udc —— 那个拔线后停在 configured 不复位。 */
    if (g_usb_type == 1) return 0;      /* 实测：1 = 插着（USB 画面），隐藏按钮 */
    m = g_menu_stat();
    p = g_pb_stat ? g_pb_stat() : 0;
    sp = g_sp_stat ? g_sp_stat() : 0;
    /* 录制中把左下角三横线挪走：它会压住相机自己的录制计时。
     * getMovRecSts() 在 viewUnified2 的 .dynsym 里，录制中返回非 0。 */
    if (g_rec_stat) {
        int r = g_rec_stat();
        int b = g_run_stat ? g_run_stat() : 0;
        int c = g_dir_stat ? g_dir_stat() : 0;
        int d = g_mode_stat ? g_mode_stat() : 0;
        static int l1 = -99, l2 = -99, l3 = -99, l4 = -99;
        if (r != l1) { l1 = r; klog("RA", r); }
        if (b != l2) { l2 = b; klog("RB", b); }
        if (c != l3) { l3 = c; klog("RC", c); }
        if (d != l4) { l4 = d; klog("RD", d); }
        /* 拨到电影档 或 正在录 → 三横线让位（它会压住录制计时） */
        if (d != 0) return 0;
        if (c != 0) return 0;
        if (b != 0) return 0;
        if (r == 2) return 0;
    }
    return (m | p | sp) == 0;
}

/* 找 [heap] 范围（只读 /proc/self/maps） */
static int maps_heap(unsigned *lo, unsigned *hi)
{
    static char mb[8192];
    long fd, have = 0, i;
    int got = 0;
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)"/proc/self/maps", 0u, 0u);
    if (fd < 0) return 0;
    have = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)mb, (uint32_t)(sizeof mb - 1));
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    if (have <= 0) return 0;
    mb[have] = 0;
    for (i = 0; i + 7 < have; i++) {
        if (mb[i] != '[' ) continue;
        if (!(mb[i+1]=='h' && mb[i+2]=='e' && mb[i+3]=='a' && mb[i+4]=='p' && mb[i+5]==']')) continue;
        {
            long k = i; unsigned a = 0, b = 0; int dash = 0;
            while (k > 0 && mb[k-1] != '\n') k--;
            for (; k < i; k++) {
                int c = mb[k];
                if (c == '-') { dash = 1; continue; }
                if (c >= '0' && c <= '9') { unsigned *t = dash ? &b : &a; *t = *t * 16u + (unsigned)(c - '0'); }
                else if (c >= 'a' && c <= 'f') { unsigned *t = dash ? &b : &a; *t = *t * 16u + (unsigned)(c - 'a' + 10); }
                else break;
            }
            if (a && b > a) { *lo = a; *hi = b; got = 1; }
        }
        break;
    }
    return got;
}

/* 按名字找模块装载基址（如 "viewUnified4.so"） */
static unsigned mod_base(const char *name, int nlen)
{
    static char mb[8192];
    long fd, have, i;
    unsigned found = 0;
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)"/proc/self/maps", 0u, 0u);
    if (fd < 0) return 0;
    have = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)mb, (uint32_t)(sizeof mb - 1));
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    if (have <= 0) return 0;
    mb[have] = 0;
    for (i = 0; i + nlen < have; i++) {
        int k2, ok = 1;
        for (k2 = 0; k2 < nlen; k2++) if (mb[i + k2] != name[k2]) { ok = 0; break; }
        if (!ok) continue;
        {
            long k = i; unsigned a = 0;
            while (k > 0 && mb[k-1] != '\n') k--;
            for (; k < i; k++) {
                int c = mb[k];
                if (c >= '0' && c <= '9') a = a * 16u + (unsigned)(c - '0');
                else if (c >= 'a' && c <= 'f') a = a * 16u + (unsigned)(c - 'a' + 10);
                else break;
            }
            found = a;
        }
        break;
    }
    return found;
}

/* 一次性探针：Fn 打开时找 Fn 视图候选（+0x17C<=11 且 +0x398==1） */
static void fn_view_probe(void)
{
    static int done;
    unsigned lo = 0, hi = 0, p, start;
    int found = 0;
    if (done) return;
    if (!maps_heap(&lo, &hi)) { klog("FNHEAP", 0); return; }
    done = 1;
    klog("FNV4", mod_base("viewUnified4.so", 15));
    klog("FNHL", lo);
    klog("FNHH", hi);
    if (hi < lo + 0x1000u) return;
    start = (hi - 0x400u) & ~3u;
    if (start > lo + 0x400000u) start = lo + 0x400000u;   /* 最多扫 4MB */
    for (p = start; p > lo + 4u && found < 6; p -= 4u) {
        unsigned v = *(volatile unsigned *)p;
        if (v > 11u) continue;
        if (*(volatile unsigned *)(p + 0x398u) != 1u) continue;
        klog("FNV", p);
        klog("FNVC", v);
        klog("FNVP", *(volatile unsigned *)p);
        found++;
    }
    klog("FNN", (unsigned)found);
}

/* ---- Fn 视图定位（照 tinthien7918/sony-a7c-lut-and-menu 的 FW 2.03 偏移） ----
 * pViewManager = [libObj + 0x148D34C]
 * getWidget    = libObj + 0x139719
 * 当前槽位     = [Fn视图 + 0x17C]                                        */
#define FN_VM_SLOT_OFF   0x148D34Cu
#define FN_GETWGT_OFF    0x00139719u
#define FN_BELT_ID       0xE22901F2u

typedef unsigned (*vw_getwgt_fn)(unsigned, unsigned);

static unsigned fn_view_find(unsigned *out_belt)
{
    unsigned lib = libobj_base();
    unsigned vm, cnt, entries, i;
    vw_getwgt_fn gw;
    if (!lib) return 0;
    vm = *(volatile unsigned *)(lib + FN_VM_SLOT_OFF);
    if (vm < 0x1000u) return 0;
    cnt = *(volatile unsigned *)vm;
    entries = *(volatile unsigned *)(vm + 0x20u);
    if (!entries || cnt == 0u || cnt > 128u) return 0;
    gw = (vw_getwgt_fn)(lib + FN_GETWGT_OFF);
    for (i = cnt; i > 0; i--) {
        unsigned ent = entries + (i - 1u) * 16u;
        unsigned vwrap = *(volatile unsigned *)(ent + 4u);
        unsigned cand[2];
        int c;
        if (!vwrap) continue;
        cand[0] = vwrap;
        cand[1] = *(volatile unsigned *)(vwrap + 0x18u);
        for (c = 0; c < 2; c++) {
            unsigned v = cand[c];
            unsigned w, b;
            if (!v) continue;
            w = gw(v, FN_BELT_ID);
            if (!w) continue;
            b = w;
            if (b && *(volatile unsigned *)(v + 0x178u) == b) {
                if (out_belt) *out_belt = b;
                return v;
            }
        }
    }
    return 0;
}

/* ---- Fn 选中项差分探针 ----
 * Fn 打开时把 heap 前 4MB 存进 .bss 快照；之后若出现 /tmp/jiritsu/fn_diff，
 * 就再读一遍 heap 与快照逐字比较，把变化过的地址记进日志（最多 8 处）。
 * 用法：打开 Fn（拍 A）→ 按一次方向键 → 我写触发文件（拍 B + diff）。 */
#define FN_SNAP_MAX (4u * 1024u * 1024u)
static unsigned char g_fn_snap[FN_SNAP_MAX];
static unsigned g_fn_snap_lo;
static unsigned g_fn_snap_len;
static int g_fn_snap_ok;

static void fn_snap_take(unsigned lo, unsigned hi)
{
    unsigned n = hi - lo;
    unsigned i;
    if (n > FN_SNAP_MAX) n = FN_SNAP_MAX;
    g_fn_snap_lo = lo;
    g_fn_snap_len = n;
    for (i = 0; i < n; i++) g_fn_snap[i] = *(volatile unsigned char *)(lo + i);
    g_fn_snap_ok = 1;
    klog("FNSA", lo);
    klog("FNSN", n);
}

static void fn_diff_run(void)
{
    unsigned lo = 0, hi = 0, i;
    int shown = 0;
    if (!g_fn_snap_ok) return;
    if (!maps_heap(&lo, &hi)) return;
    if (lo != g_fn_snap_lo) { klog("FNDR", lo); return; }
    for (i = 0; i < g_fn_snap_len && shown < 8; i += 4) {
        unsigned now = *(volatile unsigned *)(lo + i);
        unsigned old;
        if (i + 4 > g_fn_snap_len) break;
        old = (unsigned)g_fn_snap[i] | ((unsigned)g_fn_snap[i+1] << 8) |
              ((unsigned)g_fn_snap[i+2] << 16) | ((unsigned)g_fn_snap[i+3] << 24);
        if (now == old) continue;
        klog("FNDA", lo + i);
        klog("FNDO", old);
        klog("FNDN", now);
        shown++;
    }
    klog("FNDC", (unsigned)shown);
}

static int file_exists(const char *p)
{
    long fd = sys3(SYS_open, (uint32_t)(uintptr_t)p, 0u, 0u);
    if (fd < 0) return 0;
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    return 1;
}

/* ---- Fn 菜单触控（方案 A：固定几何，一级菜单快速点选） ----
 * 注入方式与原生菜单触控载荷一致：OSAL 输入队列 qid 0x7a0020，
 * msg[0]=键码, msg[2]=1 按下 / 0 抬起。
 * 键码：UP 0x0003, DOWN 0x0030, ENTER 0x01ac。 */
#define FN_QID      0x7a0020u
#define KEY_UP      0x0003u   /* KEY_TACT_UP   */
#define KEY_DOWN    0x0030u   /* KEY_TACT_DOWN */
#define KEY_RIGHT   0x01afu   /* KEY_TACT_RIGHT 实测右移 */
#define KEY_LEFT    0x0015u   /* KEY_TACT_LEFT  */
#define KEY_ENTER   0x01acu   /* KEY_TACT_ENTER */

/* 实测布局：6 列 x 2 行（与上游 ZV-E10 同构，640 宽屏）
 * 你的点击 (65,345)->第1项, (601,351)->第6项, (37,402)->第7项 全部吻合 */
#define FN_COLS     6
#define FN_ROWS     2
#define FN_TOP_Y    260     /* 小于此 y = 上方取景区（点它=取消 Fn） */
#define FN_ROW_Y    370     /* 第二行分界 */

static int g_fn_cur;          /* 自己记的当前选中项（0..11） */
static int g_fn_was_open;     /* 上一拍 Fn 是否打开，用于检测「刚打开」 */
static int g_fn_dstage;       /* 差分阶段：0 空闲 / 1 已拍快照等待 / 2 已完成 */
static unsigned g_fn_dt0;     /* 拍快照的时刻（ms） */

static int fn_key(unsigned int code)
{
    void *m = 0;
    int i;
    if (!g_osal_alloc || !g_osal_send) return -1;
    if (g_osal_alloc(FN_QID, &m, 16, 100) != 0 || !m) return -1;
    *(volatile unsigned int *)m = code;
    *((volatile unsigned int *)m + 1) = 0u;
    *((volatile unsigned int *)m + 2) = 1u;          /* 按下 */
    *((volatile unsigned int *)m + 3) = 0u;
    g_osal_send(FN_QID, m, 16);
    for (i = 0; i < 160000; i++) { }                 /* 让固件把按下事件吃掉 */
    if (g_osal_alloc(FN_QID, &m, 16, 100) != 0 || !m) return -1;
    *(volatile unsigned int *)m = code;
    *((volatile unsigned int *)m + 1) = 0u;
    *((volatile unsigned int *)m + 2) = 0u;          /* 抬起 */
    *((volatile unsigned int *)m + 3) = 0u;
    g_osal_send(FN_QID, m, 16);
    for (i = 0; i < 80000; i++) { }
    return 0;
}

/* 点 Fn 格子：先把选中项顶到第一格（未知当前项也不能错），再下移到目标，最后 ENTER */
/* A7C Fn 槽位跳转（照 menu_touch_full.c 的 ViewFnMenu 键转义）
 * d: 0=RIGHT(+1 mod12) 1=LEFT(-1 mod12) 2=DOWN(<=5:+6, 6..10:-5, 11:0) 3=UP(>5:-6, 1..5:+5, 0:11) */
static unsigned fn_next_slot_u(unsigned s, int d)
{
    if (d == 0) return (s == 11u) ? 0u : s + 1u;
    if (d == 1) return (s == 0u) ? 11u : s - 1u;
    if (d == 2) return (s <= 5u) ? s + 6u : ((s <= 10u) ? s - 5u : 0u);
    return (s > 5u) ? s - 6u : ((s >= 1u) ? s + 5u : 11u);
}

/* BFS 最短路径，返回步数并写路径方向 */
static unsigned fn_path_find(unsigned src, unsigned dst, unsigned char *dirs)
{
    unsigned char prev[12], pdir[12], queue[12];
    unsigned qh = 0, qt = 0, k, u, d, len = 0, cur;
    for (k = 0; k < 12u; k++) { prev[k] = 0xFFu; pdir[k] = 0u; }
    prev[src] = (unsigned char)src;
    queue[qt++] = (unsigned char)src;
    while (qh < qt) {
        u = queue[qh++];
        if (u == dst) break;
        for (d = 0; d < 4u; d++) {
            unsigned v = fn_next_slot_u(u, (int)d);
            if (v < 12u && prev[v] == 0xFFu) {
                prev[v] = (unsigned char)u;
                pdir[v] = (unsigned char)d;
                queue[qt++] = (unsigned char)v;
            }
        }
    }
    if (prev[dst] == 0xFFu) return 0u;
    cur = dst;
    while (cur != src && len < 12u) { dirs[len++] = pdir[cur]; cur = prev[cur]; }
    /* dirs 里是逆序，翻正 */
    for (k = 0; k < len / 2u; k++) {
        unsigned char t = dirs[k]; dirs[k] = dirs[len - 1u - k]; dirs[len - 1u - k] = t;
    }
    return len;
}

static void fn_tap(int x, int y)
{
    int col, row, idx, i;
    unsigned belt = 0, v, cur = 0, steps;
    unsigned char dirs[12];
    static const unsigned dir_key[4] = { 0x01AFu, 0x0015u, 0x0030u, 0x0003u };
    if (x < 0 || y < 0) return;
    if (y < FN_TOP_Y) return;
    if (x < 110) col = 0;
    else if (x < 215) col = 1;
    else if (x < 320) col = 2;
    else if (x < 425) col = 3;
    else if (x < 530) col = 4;
    else col = 5;
    row = (y >= FN_ROW_Y) ? 1 : 0;
    idx = row * FN_COLS + col;
    if (idx < 0) idx = 0;
    if (idx > 11) idx = 11;
    v = fn_view_find(&belt);
    if (!v) { klog("FNNOVIEW", 0); return; }      /* 找不到视图：不动 */
    cur = *(volatile unsigned *)(v + 0x17Cu);
    if (cur > 11u) cur = 0u;
    klog("FNTAP", (unsigned)idx);
    klog("FNCUR", cur);
    steps = fn_path_find(cur, (unsigned)idx, dirs);
    klog("FNSTEP", steps);
    for (i = 0; i < (int)steps; i++) fn_key(dir_key[dirs[i] & 3u]);
    fn_key(KEY_ENTER);
    g_fn_cur = idx;
}

static void show(int active)
{
    ui.layer_active(ui.layer, active);
}

static void tick(void *self);

/* Main layer + widgets are created from the first tick, not from the
 * touch-hook call stack.  This avoids the nondeterministic create_layer
 * crash seen when Sony's layer API is called synchronously from the hook. */
static int init_ui(void)
{
    if (ui.init_done) return 0;
    ui.layer_id = ui.make_id(ID_MAIN);
    ui.layer = ui.create_layer(ui.system, &ui.layer_id);
    if (!ui.layer) return -4;
    ui.layer_active(ui.layer, 0);
    ui.layer_clear(ui.layer, 1);
    /* move_last 只做一次：图层刚创建、还没激活时排到最上层。
     * 每次 show(1) 都调 move_last 会在「关闭→再打开」第二次把图层链表搞坏，
     * 实测第二次呼出浮层必崩。 */
    ui.move_last(ui.layer);
    dbg_mark('d');

    ui.background = make(0);
    ui.card_border = make(0);
    ui.card_panel = make(0);
    ui.header_accent = make(0);
    ui.header_divider = make(0);
    if (!ui.background || !ui.card_border || !ui.card_panel || !ui.header_accent ||
        !ui.header_divider) return -5;
    for (int i = 0; i < ADJ_COUNT; i++) {
        ui.panels[i] = make(0);
        ui.accents[i] = make(0);
        if (!ui.panels[i] || !ui.accents[i]) return -5;
    }
    for (int i = ADJ_COUNT; i < ADJ_COUNT + 9; i++) {
        ui.panels[i] = make(0);
        if (!ui.panels[i]) return -5;
    }
    for (int i = 0; i < ADJ_COUNT + 21; i++) {
        ui.labels[i] = make(1);
        if (!ui.labels[i]) return -5;
    }
    dbg_mark('e');

    ui.btn_tune = make(0);
    ui.btn_tune_label = make(1);
    if (!ui.btn_tune || !ui.btn_tune_label) return -5;
    dbg_mark('f');

    ui.adj_bg = make(0);
    ui.btn_back = make(0);
    ui.btn_back_label = make(1);
    if (!ui.adj_bg || !ui.btn_back || !ui.btn_back_label) return -5;
    dbg_mark('g');
    for (int i = 0; i < ADJ_COUNT; i++) {
        ui.adj_rows[i] = make(0);
        ui.adj_minus[i] = make(0);
        ui.adj_plus[i] = make(0);
        ui.adj_minus_label[i] = make(1);
        ui.adj_plus_label[i] = make(1);
        if (!ui.adj_rows[i] || !ui.adj_minus[i] || !ui.adj_plus[i] ||
            !ui.adj_minus_label[i] || !ui.adj_plus_label[i]) return -5;
    }
    for (int i = 0; i < ADJ_COUNT * 2; i++) {
        ui.adj_labels[i] = make(1);
        if (!ui.adj_labels[i]) return -5;
    }
    resolve_vu();
    /* 左下角三横线按钮：挂到常驻 ticker 图层 */
    {
        static const unsigned char C_HAMB_BG[4] = { 0, 0, 0, 0 };         /* 全透明 */
        static const unsigned char C_HAMB_BAR[4] = { 255, 255, 255, 179 }; /* 约 70% */
        ui.hamb_bg = make_in(0, &ui.ticker_layer_id);
        if (!ui.hamb_bg) return -5;
        ui.set_color(ui.hamb_bg, C_HAMB_BG);
        for (int i = 0; i < 3; i++) {
            ui.hamb_bar[i] = make_in(0, &ui.ticker_layer_id);
            if (!ui.hamb_bar[i]) return -5;
            ui.set_color(ui.hamb_bar[i], C_HAMB_BAR);
        }
        ui.hamb_shown = 1;
        hamb_layout(1);
    }
    dbg_mark('h');
    adj_hide();
    dbg_mark('i');
    ui.init_done = 1;
    return 0;
}

__attribute__((visibility("default")))
int a7c_look_attach_v1(void *system, unsigned tid, void *fn)
{
    dbg_mark('a');
    if (!fn) return -7;
    g_dlsym = (dlsym_fn)fn;
    if (ui.attached || !system || (uintptr_t)system < 0x10000u ||
        tid != (uint32_t)sys3(SYS_gettid, 0u, 0u, 0u)) return -1;
    if (resolve()) return -2;
    dbg_mark('b');
    ui.system = system;
    ui.tid = tid;
    ui.keys = get_instance_fn();
    if (!ui.keys || (uintptr_t)ui.keys < 0x10000u || menu_pressed(ui.keys) < 0) return -3;
    look_menu_init(&ui.menu);
    adj_bank_init();
    manifest_load();
    dbg_mark('c');

    ui.ticker = lk_calloc(0x200u);
    if (!ui.ticker || !ui.widget_ctor) return -5;
    ui.widget_ctor(ui.ticker);
    uintptr_t *original = *(uintptr_t **)ui.ticker;
    uintptr_t expected = (uintptr_t)api("_ZN2ux6wgtsys10WidgetBase9onAnimateEv");
    if (!original || !expected || original[32] != expected) return -6;
    lk_memcpy(ui.vtable, original - 2, sizeof ui.vtable);
    ui.vtable[34] = (uintptr_t)tick;
    *(uintptr_t **)ui.ticker = ui.vtable + 2;
    dbg_mark('j');

    ui.ticker_layer_id = ui.make_id(ID_TICK);
    ui.ticker_layer = ui.create_layer(system, &ui.ticker_layer_id);
    if (!ui.ticker_layer) return -4;
    ui.layer_clear(ui.ticker_layer, 0);
    ui.set_layer(ui.ticker, &ui.ticker_layer_id);
    ui.layer_active(ui.ticker_layer, 1);
    dbg_mark('k');

    ui.attached = ui.running = 1;
    ui.set_animate(ui.ticker, 1);
    dbg_mark('l');
    return 0;
}

/* 面板整体 X 偏移：-388 = 靠左（默认），0 = 靠右（原厂位置） */
int g_panel_dx = -388;

#define LOOK_FLAG "/tmp/jiritsu/look_open"
static uint32_t look_flag_last;

/* 停止开关轮询：PC 端在换库前写下 STOP_PATH，本实例看到即自毁。
 * 250ms 一次，避免每帧都 open() 拖累动画线程。 */
static uint32_t stop_check_last;

static int stop_poll(uint32_t now)
{
    long fd;
    if ((uint32_t)(now - stop_check_last) < 250u) return 0;
    stop_check_last = now;
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)STOP_PATH, 0u, 0u);
    if (fd < 0) return 0;
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    sys3(SYS_unlink, (uint32_t)(uintptr_t)STOP_PATH, 0u, 0u);
    return 1;
}

static void check_look_flag(uint32_t now)
{
    char c = 0;
    long fd;
    if ((uint32_t)(now - look_flag_last) < 200u) return;
    look_flag_last = now;
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)LOOK_FLAG, 0u, 0u);
    if (fd < 0) return;
    sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)&c, 1u);
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    if (c != '1') return;
    sys3(SYS_unlink, (uint32_t)(uintptr_t)LOOK_FLAG, 0u, 0u);
    if (!ui.menu.visible) {
        /* 不要 look_menu_init() —— 它会把 sel/page 清零，导致上次选择丢失。
         * init_ui() 已经初始化过；这里只恢复可见并重绘，保留 sel/page。 */
        ui.menu.selected = -1;   /* 清掉旧的高亮按下态，选择 sel 保留 */
        ui.menu.touch_ready = ui.menu.touching = 0;
        ui.menu.btn = 0;
        ui.menu.visible = 1;
        g_tab = 0;
        lut.cur = 0;
        g_lut_ok = 1;
        dbg_mark('O');           /* 打开路径起点 */
        draw();
        dbg_mark('D');           /* draw 完成 */
        show(1);
        dbg_mark('P');           /* show(1) 完成 */
    }
}

/* 微调页整行二分：每行 208 px 从中间切开，左半 -1、右半 +1。
 * 返回 row*2 + (0=减, 1=加)，-1 = 没点中。
 * 以前只有底部信息行的两端 46 px 能调，得先点行选中、再点小箭头，
 * 手指在取景屏上根本压不准；现在点哪行就调哪行，热区整条 208×36。 */
static int hit_adj(int x, int y)
{
    int row, mid;
    if (x < STRIP_X0 || x >= STRIP_X1) return -1;
    if (y < STRIP_Y0 || y >= STRIP_Y0 + ADJ_COUNT * STRIP_STEP) return -1;
    row = (y - STRIP_Y0) / STRIP_STEP;
    if (row < 0 || row >= ADJ_COUNT) return -1;
    mid = (STRIP_X0 + STRIP_X1) / 2;
    return row * 2 + ((x >= mid) ? 1 : 0);
}

/* 信息行整条一分为二：左半 = 减/上一页，右半 = 加/下一页。
 * 之前只认两端 46 px 的热区，手指很难点中；现在整条 208 px 都能响应。 */
static int hit_sld(int x, int y)
{
    int mid;
    if (y < SLD_Y0 - 6 || y >= SLD_Y1 + 6) return 0;
    if (x < STRIP_X0 - 6 || x > STRIP_X1 + 6) return 0;
    mid = (STRIP_X0 + STRIP_X1) / 2;
    return (x < mid) ? 1 : 2;
}

/* 微调页现在是「整行左右二分」：点某行左半 = 该行 -1，右半 = +1。
 * row 直接来自命中判定，不再依赖 adj.sel，所以点哪行就调哪行。 */
static void adj_nudge_row(int row, int delta)
{
    int lo, hi;
    if (row < 0 || row >= ADJ_COUNT) return;
    adj_range(row, &lo, &hi);
    adj.sel = row;
    adj.v[row] += delta;
    if (adj.v[row] < lo) adj.v[row] = lo;
    if (adj.v[row] > hi) adj.v[row] = hi;
    if (g_sel_slot > 0) {
        int rc = lay_apply(g_sel_slot, adj_pack());
        a7c_look_dbg_v1[rc ? 7 : 6]++;
    }
    dbg_mark('N');
    draw();
}

static void adj_nudge(int delta)
{
    adj_nudge_row(adj.sel, delta);
}

static void str_nudge(int delta)
{
    adj_nudge_row(ADJ_ROW_STRENGTH, delta);
}

static void page_move(int delta)
{
    int pages = (grp_count() + LOOK_VISIBLE - 1) / LOOK_VISIBLE;
    int p = ui.menu.page + delta;
    if (p < 0 || p >= pages) return;
    ui.menu.page = p;
    draw();
}

static void btn_action(int btn)
{
    if (btn == 1) {
        if (g_tab == 2) {                 /* 导入页：刷新目录 */
            sd_scan();
            g_lut_ok = 1;
            dbg_mark('M');
            draw();
        } else {                          /* 滤镜 / 微调：单击 = 只清微调参数 */
            reset_current();
            draw();
        }
    } else if (btn == 11) {               /* 长按「重置」：全部归零 + 回原片 */
        reset_all();
        ui.menu.sel = 0;                  /* 列表高亮回到「原片」 */
        ui.menu.page = 0;
        draw();
    } else if (btn == 2) {                /* 原片 */
        look_off();
    } else if (btn == 9) {                /* 点左侧取景区 = 关闭浮层 */
        ui.menu.visible = 0;
        dbg_mark('X'); show(0); dbg_mark('Y');
    } else {                              /* 第三个按钮 */
        dbg_mark('B');
        if (g_tab == 2) {
            /* 导入页：真正导入选中包，成功后回滤镜页，**不关闭浮层**
             * （还要选档才看得到效果）。 */
            int i2 = lut.page * LOOK_VISIBLE + lut.cur;
            if (i2 <= lut.count) {
                int rc = lut_import(i2);
                a7c_look_dbg_v1[rc ? 7 : 6]++;
                dbg_mark('K');
                if (rc == 0) g_tab = 0;
            }
            draw();
        } else {
            /* 滤镜页/微调页：应用当前档 + **关闭浮层**。
             * 以前这里只 lay_apply 不关闭，而「点左侧取景区关闭」那条路
             * 因为会连带触发对焦被禁用了，结果就没有顺手的关闭入口。
             * 现在点「应用」= 应用并收起浮层，符合直觉。
             * 注意：即使当前是「原片」（g_sel_slot == 0）也要关闭，
             * 否则用户会觉得按钮没反应。 */
            if (g_sel_slot > 0) {
                int rc = lay_apply(g_sel_slot, adj_pack());
                a7c_look_dbg_v1[rc ? 7 : 6]++;
            }
            ui.menu.visible = 0;
            dbg_mark('X'); show(0); dbg_mark('Y');
        }
    }
}


static void row_action(int row)
{
    if (g_tab == 1) { adj.sel = row; draw(); }
    else if (g_tab == 2) lut_pick_row(row);
    else look_pick_row(row);
}

/* ---- 触摸注入探针 ----------------------------------------------------
 * 触发方式：PC 端写 /tmp/jiritsu/tp，内容 "x y"（中间空格或换行都行）。
 * 读到即注入一次 move -> press -> release，然后删掉文件。
 * 日志：/tmp/u.log 里出现 T（开始注入）与 U（注入完成）。
 * 目的：验证 2.03 的原生菜单控件到底响不响应合成触摸。
 */
#define TP_PATH "/tmp/jiritsu/tp"

static int tp_num(const char *p, int *out)
{
    int v = 0, n = 0;
    while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
    while (*p >= '0' && *p <= '9') { v = v * 10 + (*p - '0'); p++; n++; }
    *out = v;
    return n;
}

/* 延迟注入 + 多点位排程。
 * 触发文件 /tmp/jiritsu/tp 每行一条："x y delay_ms [btn]"
 * 例：
 *   300 40 5000 1
 *   320 150 9000 1
 * USB 连着时相机会弹「请检查所连接的设备」，所以写入后立刻拔线、打开原生
 * 菜单，到点自动注入。日志标记：W=排程  T=注入  U=完成  X=队列满 */
#define TP_MAX 8
static struct { int x, y, btn; uint32_t at; } g_tp[TP_MAX];
static int g_tp_n;

static void tp_fire(uint32_t now, int x, int y, int btn)
{
    dbg_mark('T');
    ui.post_move(ui.system, 0, (short)x, (short)y, now);
    ui.post_press(ui.system, 0, (unsigned char)btn, now + 1u);
    ui.post_release(ui.system, 0, (unsigned char)btn, now + 2u);
    dbg_mark('U');
}

static void tp_sched(uint32_t now)
{
    for (int i = 0; i < g_tp_n; ) {
        if ((int32_t)(now - g_tp[i].at) >= 0) {
            tp_fire(now, g_tp[i].x, g_tp[i].y, g_tp[i].btn);
            for (int k = i; k + 1 < g_tp_n; k++) g_tp[k] = g_tp[k + 1];
            g_tp_n--;
        } else {
            i++;
        }
    }
}

static void tp_poll(uint32_t now)
{
    static uint32_t last;
    char buf[192];

    tp_sched(now);
    if (!ui.post_move || !ui.post_press || !ui.post_release) return;
    if ((uint32_t)(now - last) < 250u) return;
    last = now;

    long fd = sys3(SYS_open, (uint32_t)(uintptr_t)TP_PATH, 0u, 0u);
    if (fd < 0) return;
    long n = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)buf, (uint32_t)(sizeof buf - 1));
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    sys3(SYS_unlink, (uint32_t)(uintptr_t)TP_PATH, 0u, 0u);
    if (n <= 0) return;
    buf[n] = 0;

    const char *p = buf;
    while (*p && g_tp_n < TP_MAX) {
        while (*p == '\n' || *p == '\r' || *p == ' ' || *p == '\t') p++;
        if (!*p) break;
        int x = 0, y = 0, delay = 0, btn = 1;
        if (!tp_num(p, &x)) break;
        while (*p == ' ' || *p == '\t') p++;
        while (*p >= '0' && *p <= '9') p++;
        if (!tp_num(p, &y)) break;
        while (*p == ' ' || *p == '\t') p++;
        while (*p >= '0' && *p <= '9') p++;
        tp_num(p, &delay);
        while (*p == ' ' || *p == '\t') p++;
        if (*p >= '0' && *p <= '9') { tp_num(p, &btn); while (*p >= '0' && *p <= '9') p++; }
        g_tp[g_tp_n].x = x; g_tp[g_tp_n].y = y; g_tp[g_tp_n].btn = btn;
        g_tp[g_tp_n].at = now + (uint32_t)delay;
        g_tp_n++;
        while (*p && *p != '\n') p++;
    }
    if (g_tp_n) dbg_mark('W'); else dbg_mark('X');
}

/* ---- ViewManager 结构 dump（只读，不写任何东西） ----------------------
 * 触发：/tmp/jiritsu/vmd 内容 "delay_ms"，到点把结构写成文本到 /tmp/jiritsu/vm.txt。
 * USB 连着时相机弹「请检查所连接的设备」看不到原生菜单，所以：写入后拔线、
 * 打开原生菜单，到点 dump，再插回 USB 读文件。
 * 目的：找出「原生菜单视图」在 view manager 里的条目与 vtable 值。
 */
#define VMD_PATH "/tmp/jiritsu/vmd"
#define VMO_PATH "/tmp/jiritsu/vm3.txt"

static char g_vmbuf[3072];
static int g_vm_len;
static int g_memfd = -1;

/* 安全读：先用 /proc/self/maps 建可读区间表，地址落在区间内才直接解引用。
 * 直接裸解引用未映射地址会 SIGSEGV 打死 im.elf（实测崩过一次）；
 * pread64 又要 64 位偏移约定，容易踩坑。这条路两者都避开。 */
#define VMAP_MAX 768   /* maps 1209 行，可读段约 600；192 不够，高地址堆段会漏 */
static struct { unsigned lo, hi; } g_map[VMAP_MAX];
static int g_map_n;

static int hexv(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static const char *parse_hex(const char *p, unsigned *out)
{
    unsigned v = 0; int d, n = 0;
    while ((d = hexv(*p)) >= 0) { v = (v << 4) | (unsigned)d; p++; n++; }
    if (!n) return 0;
    *out = v;
    return p;
}

/* /proc/self/maps 是伪文件：单次 read 只回 ~2 KB，必须循环读。
 * 但大 buffer 会让 bss 涨到 200 KB（defer59..62 崩过一次），
 * 所以这里用 8 KB 分块、逐块解析，跨块的行留到下一块拼接。 */
static void maps_parse_line(char *line)
{
    unsigned lo = 0, hi = 0;
    const char *q = parse_hex(line, &lo);
    if (!q || *q != '-') return;
    q = parse_hex(q + 1, &hi);
    if (!q || *q != ' ') return;
    q++;
    if (q[0] == 'r' && hi > lo && g_map_n < VMAP_MAX) {
        g_map[g_map_n].lo = lo;
        g_map[g_map_n].hi = hi;
        g_map_n++;
    }
}

static void maps_load(void)
{
    static char mbuf[8192];
    long fd, have = 0;
    g_map_n = 0;
    fd = sys3(SYS_open, (uint32_t)(uintptr_t)"/proc/self/maps", 0u, 0u);
    if (fd < 0) return;
    for (;;) {
        long r, rest;
        char *p;
        if (have >= (long)sizeof mbuf - 1) break;
        r = sys3(SYS_read, (uint32_t)fd,
                 (uint32_t)(uintptr_t)(mbuf + have),
                 (uint32_t)(sizeof mbuf - 1 - have));
        if (r <= 0) break;
        have += r;
        mbuf[have] = 0;
        p = mbuf;
        for (;;) {
            char *nl = 0, *q;
            for (q = p; *q; q++) if (*q == '\n') { nl = q; break; }
            if (!nl) break;
            *nl = 0;
            maps_parse_line(p);
            p = nl + 1;
        }
        rest = have - (long)(p - mbuf);
        for (long i = 0; i < rest; i++) mbuf[i] = p[i];
        have = rest;
        if (g_map_n >= VMAP_MAX) break;
    }
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
}

static int safe_rd32(unsigned va, unsigned *out)
{
    if (!g_map_n) maps_load();
    for (int i = 0; i < g_map_n; i++) {
        if (va >= g_map[i].lo && va + 4u <= g_map[i].hi) {
            *out = *(volatile unsigned *)(uintptr_t)va;
            return 1;
        }
    }
    return 0;
}

static void vmb_put(const char *s)
{
    while (*s && g_vm_len < (int)sizeof g_vmbuf - 1) g_vmbuf[g_vm_len++] = *s++;
}
static void vmb_num(unsigned v)
{
    char t[12]; int i = 0;
    if (!v) { vmb_put("0"); return; }
    while (v && i < 11) { t[i++] = (char)('0' + (v % 10)); v /= 10; }
    while (i) { char c = t[--i]; if (g_vm_len < (int)sizeof g_vmbuf - 1) g_vmbuf[g_vm_len++] = c; }
}
static void vmb_hex(unsigned v)
{
    static const char H[] = "0123456789abcdef";
    char t[8];
    vmb_put("0x");
    for (int i = 0; i < 8; i++) t[i] = H[(v >> (28 - i * 4)) & 15u];
    for (int i = 0; i < 8; i++) if (g_vm_len < (int)sizeof g_vmbuf - 1) g_vmbuf[g_vm_len++] = t[i];
}

static void vm_dump(void)
{
    unsigned pvm_addr = (unsigned)(uintptr_t)ui.p_viewmgr;
    unsigned vm = 0, cnt = 0, ent = 0;

    g_vm_len = 0;
    vmb_put("pViewManager@"); vmb_hex(pvm_addr); vmb_put("\n");
    if (!safe_rd32(pvm_addr, &vm)) { vmb_put("read pViewManager FAILED\n"); goto write_out; }
    vmb_put("vm="); vmb_hex(vm); vmb_put("\n");
    if (!vm) { vmb_put("vm is NULL\n"); goto write_out; }
    if (!safe_rd32(vm, &cnt)) { vmb_put("read cnt FAILED\n"); goto write_out; }
    if (!safe_rd32(vm + 0x20u, &ent)) { vmb_put("read entries FAILED\n"); goto write_out; }
    vmb_put("cnt="); vmb_num(cnt); vmb_put(" entries="); vmb_hex(ent); vmb_put("\n");

    /* 原始字节：2.03 的布局和 2.00 不同，先把 vm 开头 0x80 字节摊开看 */
    vmb_put("--- raw vm+0x00..0x7c ---\n");
    for (unsigned o = 0; o < 0x80u; o += 4u) {
        unsigned w = 0;
        vmb_put("+"); vmb_hex(o); vmb_put(": ");
        if (safe_rd32(vm + o, &w)) vmb_hex(w); else vmb_put("--------");
        if ((o & 0x0fu) == 0x0cu) vmb_put("\n"); else vmb_put(" ");
    }
    vmb_put("\n");
    if (!ent || cnt == 0 || cnt > 64) { vmb_put("(bad cnt/entries)\n"); goto write_out; }

    for (unsigned i = 0; i < cnt && i < 42; i++) {
        unsigned e = ent + i * 16u;
        unsigned vwrap = 0, vid = 0, vt = 0;
        if (!safe_rd32(e + 4u, &vwrap) || !safe_rd32(e + 8u, &vid)) continue;
        if (vid == 0xffffffffu) continue;
        vmb_put("["); vmb_num(i); vmb_put("] vid="); vmb_hex(vid);
        vmb_put(" wrap="); vmb_hex(vwrap);
        if (vwrap < 0x10000u || vwrap > 0x80000000u) { vmb_put(" (bad)\n"); continue; }
        if (!safe_rd32(vwrap, &vt)) { vmb_put(" (unreadable)\n"); continue; }
        vmb_put(" vt="); vmb_hex(vt); vmb_put("\n");
        for (unsigned o = 0; o < 48u; o += 4u) {
            unsigned w = 0;
            vmb_put("    +"); vmb_hex(o); vmb_put(": ");
            if (safe_rd32(vwrap + o, &w)) {
                vmb_hex(w);
                if (w > 0x10000u && w < 0x80000000u) vmb_put("  *");
            } else {
                vmb_put("--------");
            }
            vmb_put("\n");
        }
        if (vt > 0x10000u && vt < 0x80000000u) {
            for (unsigned o = 0; o < 32u; o += 4u) {
                unsigned w = 0;
                vmb_put("    vt["); vmb_num(o / 4u); vmb_put("] ");
                if (safe_rd32(vt + o, &w)) vmb_hex(w); else vmb_put("--------");
                vmb_put("\n");
            }
        }
    }

write_out:
    {
        long fd = sys3(SYS_open, (uint32_t)(uintptr_t)VMO_PATH, 0x241u, 0644u);
        if (fd < 0) { dbg_mark('e'); return; }
        sys3(SYS_write, (uint32_t)fd, (uint32_t)(uintptr_t)g_vmbuf, (uint32_t)g_vm_len);
        sys3(SYS_close, (uint32_t)fd, 0u, 0u);
        dbg_mark('G');
    }
}

static uint32_t g_vmd_at;
static int g_vmd_fired;

static void vmd_poll(uint32_t now)
{
    char buf[24];
    if (g_vmd_at && (int32_t)(now - g_vmd_at) >= 0) {
        g_vmd_at = 0;
        vm_dump();
        g_vmd_fired = 1;
        return;
    }
    if (g_vmd_fired) return;
    if (g_vmd_at) return;
    long fd = sys3(SYS_open, (uint32_t)(uintptr_t)VMD_PATH, 0u, 0u);
    if (fd < 0) return;
    long n = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)buf, (uint32_t)(sizeof buf - 1));
    sys3(SYS_close, (uint32_t)fd, 0u, 0u);
    sys3(SYS_unlink, (uint32_t)(uintptr_t)VMD_PATH, 0u, 0u);
    if (n <= 0) return;
    buf[n] = 0;
    int d = 0;
    tp_num(buf, &d);
    g_vmd_at = now + (uint32_t)(d > 0 ? d : 1);
    dbg_mark('B');
}


/* ---- 动作注入（真触控实验）------------------------------------------
 * 触发：/tmp/jiritsu/act 内容 "vid action delay_ms"（十进制或 0x 十六进制）
 * 到点后：在 pViewManager 里找到 vid 对应的 view，调它的
 *         vtable[5] = ViewBase::Action(int)，参数 action。
 * 这是**在 im.elf 进程内**执行 —— 独立进程没法跨进程调函数，
 * 所以只能由浮层的 tick 来干。
 *
 * 为什么调 Action：反汇编确认 ViewBase::Action(this,id) 会转调
 *   vt[40] = ViewBaseProduct::ProductAction(this,id)
 *   再由它依次转调 vt[64](this,id) / vt[75](this,id) / vt[65](this)
 * 而 vid=0xb6 这三个槽都是自定义实现（vid=0x11/0xb9 是空实现），
 * 所以它是真正的菜单视图。
 */
#define ACT_PATH "/tmp/jiritsu/act"

typedef void (*action_fn)(void *self, int id);


static int act_num(const char **pp)
{
    const char *p = *pp;
    int v = 0, n = 0, hex = 0;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) { hex = 1; p += 2; }
    while (1) {
        int d;
        if (*p >= '0' && *p <= '9') d = *p - '0';
        else if (hex && *p >= 'a' && *p <= 'f') d = *p - 'a' + 10;
        else if (hex && *p >= 'A' && *p <= 'F') d = *p - 'A' + 10;
        else break;
        v = v * (hex ? 16 : 10) + d;
        p++; n++;
    }
    *pp = p;
    return n ? v : -1;
}

/* 找 vid 对应的 wrap；返回 0 表示没找到 */
static unsigned act_find(int vid)
{
    unsigned pvm = (unsigned)(uintptr_t)ui.p_viewmgr;
    unsigned vm = 0, cnt = 0, ent = 0;
    if (!pvm) return 0;
    if (!safe_rd32(pvm, &vm) || !vm) return 0;
    if (!safe_rd32(vm, &cnt) || !cnt || cnt > 128) return 0;
    if (!safe_rd32(vm + 0x20u, &ent) || !ent) return 0;
    for (unsigned i = 0; i < cnt && i < 48; i++) {
        unsigned wrap = 0, v = 0;
        if (!safe_rd32(ent + i * 16u + 4u, &wrap)) continue;
        if (!safe_rd32(ent + i * 16u + 8u, &v)) continue;
        if ((int)v == vid && wrap > 0x10000u && wrap < 0x80000000u) return wrap;
    }
    return 0;
}

static void act_fire(int vid, int id)
{
    unsigned wrap = act_find(vid);
    unsigned vt = 0, fn = 0;
    if (!wrap) { dbg_mark('n'); return; }              /* n = 没找到 view */
    if (!safe_rd32(wrap, &vt) || !vt) { dbg_mark('w'); return; }
    if (!safe_rd32(vt + 0x14u, &fn) || !fn) { dbg_mark('t'); return; }  /* vt[5] */
    dbg_mark('A');
    ((action_fn)(uintptr_t)(fn & ~1u))((void *)(uintptr_t)wrap, id);
    dbg_mark('B');
}

static void act_poll(uint32_t now)
{
    static uint32_t last;
    static int pend_vid = -1, pend_id;
    static uint32_t pend_at;
    char buf[64];

    if (pend_vid >= 0 && (int32_t)(now - pend_at) >= 0) {
        int vid = pend_vid, id = pend_id;
        pend_vid = -1;
        act_fire(vid, id);
        return;
    }
    if (pend_vid >= 0) return;
    if ((uint32_t)(now - last) < 250u) return;
    last = now;
    {
        long fd = sys3(SYS_open, (uint32_t)(uintptr_t)ACT_PATH, 0u, 0u);
        long n;
        const char *p;
        int vid, id, d;
        if (fd < 0) return;
        n = sys3(SYS_read, (uint32_t)fd, (uint32_t)(uintptr_t)buf, (uint32_t)(sizeof buf - 1));
        sys3(SYS_close, (uint32_t)fd, 0u, 0u);
        sys3(SYS_unlink, (uint32_t)(uintptr_t)ACT_PATH, 0u, 0u);
        if (n <= 0) return;
        buf[n] = 0;
        p = buf;
        vid = act_num(&p);
        id = act_num(&p);
        d = act_num(&p);
        if (vid < 0 || id < 0) return;
        if (d < 0) d = 3000;
        pend_vid = vid;
        pend_id = id;
        pend_at = now + (uint32_t)d;
        dbg_mark('C');
    }
}

static void tick(void *self)
{
    if (!ui.running) return;
    if (self != ui.ticker || (uint32_t)sys3(SYS_gettid, 0u, 0u, 0u) != ui.tid) {
        ui.running = 0;
        return;
    }
    uint32_t now = now_ms();
    if (!ui.started) ui.started = now;
    a7c_look_dbg_v1[5] = ++ui.ticks;
    if (now - ui.last_tick < 15u) return;
    ui.last_tick = now;

    /* 换版握手：新库注入前 PC 端会写下 STOP_PATH，本实例优雅退场。
     * 退场后不再 draw、不再处理触摸，两个图层都置为不活动，
     * 屏幕交还给新实例，进程里只留一块不再被引用的内存。 */
    if (stop_poll(now)) {
        dbg_mark('S');
        ui.running = 0;
        if (ui.layer) ui.layer_active(ui.layer, 0);
        if (ui.ticker_layer) ui.layer_active(ui.ticker_layer, 0);
        return;
    }

    if (!ui.init_done) {
        if (init_ui()) {
            ui.running = 0;
            return;
        }
        dbg_mark('m');
        draw();
        return;
    }

    /* 对齐只设一次，而且要等文本真正绘制过一帧之后 ——
     * setHorizontalAlign 会重建文本 sprite，若在布局完成前调用会把缓存清空
     * （实测文字直接消失，试过 0 和 1 都一样）。 */
    {
        static int align_done;
        if (!align_done && ui.init_done) {
            align_done = 1;   /* setHorizontalAlign 实测无效（调了位置不变），改纯坐标法 */
        }
    }

    check_look_flag(now);
    tp_poll(now);
    vmd_poll(now);
    act_poll(now);

    int pressed = menu_pressed(ui.keys);
    if (adj.active) {
        if (pressed == 1 && !adj.menu_latch) {
            adj.menu_latch = 1;
            adj_close();
        } else if (pressed == 0) {
            adj.menu_latch = 0;
        }
    } else if (pressed >= 0) {
        /* MENU 只用于关闭已显示的浮层；不再长按呼出（由音效菜单入口打开） */
        unsigned change = look_menu_hold(&ui.menu, now,
                                         (ui.menu.visible && pressed == 1) ? 1 : 0);
        if (change & (LOOK_OPENED | LOOK_REDRAW)) draw();
        if (change & LOOK_OPENED) show(1);
        if (change & LOOK_CLOSED) { dbg_mark('X'); show(0); dbg_mark('Y'); }
    }

    short x = 32767, y = 32767;
    ui.mouse_position(ui.system, 0, &x, &y);
    int state = ui.mouse_state(ui.system, 0, 0);

    panel_probe();
    usb_probe();
    key_probe();
    bkt_poll(now_ms());

    /* Fn 刚打开 → 默认聚焦第 1 项，我们的跟踪值同步归零 */
    if (g_fn_stat) {
        int fo = g_fn_stat() ? 1 : 0;
        if (fo && !g_fn_was_open) {
            unsigned hlo = 0, hhi = 0;
            g_fn_dstage = 0;
            (void)hlo; (void)hhi;
            g_fn_dstage = 0;
            {
                unsigned belt = 0;
                unsigned v = fn_view_find(&belt);
                unsigned slot = 0;
                klog("FNVIEW", v);
                klog("FNBELT", belt);
                if (v) { slot = *(volatile unsigned *)(v + 0x17Cu); klog("FNSLOT", slot); }
            }
        }
        if (g_fn_dstage == 1 && fo && (unsigned)now_ms() - g_fn_dt0 > 4000u) {
            fn_diff_run();
            g_fn_dstage = 2;
        }
        g_fn_was_open = fo;
    }

    /* 左下角按钮：浮层 / 音效菜单 / Fn 菜单打开时让位 */
    {
        int fn_open = (g_fn_stat && g_fn_stat()) ? 1 : 0;
        int want = (!ui.menu.visible && !MENU_OPEN_FLAG && in_live_view() && !fn_open);
        if (want != ui.hamb_shown) { ui.hamb_shown = want; hamb_layout(want); }
    }

    /* 触摸坐标探针：按下时把 原始坐标 + flip/rot 记下来，
     * 用来判断自拍位是否会镜像坐标。 */
    if (state == 5) {
        static int lx = -999, ly = -999;
        if (x != lx || y != ly) {
            char b[64];
            int n = (int)lk_snprintf(b, sizeof b, "pat=%d x=%d y=%d\n",
                                     g_panel_state, (int)x, (int)y);
            long fd = sys3(SYS_open, (uint32_t)(uintptr_t)"/tmp/jiritsu/touch.txt", 0x441u, 0644u);
            lx = x; ly = y;
            if (fd >= 0) {
                sys3(SYS_write, (uint32_t)fd, (uint32_t)(uintptr_t)b, (uint32_t)n);
                sys3(SYS_close, (uint32_t)fd, 0u, 0u);
            }
        }
    }

    if ((uint32_t)state != ui.last_touch) {
        ui.last_touch = (uint32_t)state;
        /* Fn 菜单打开时：点哪一格就把高亮移过去并确认（方案 A） */
        if (state == 5 && !ui.menu.visible && !MENU_OPEN_FLAG && g_fn_stat && g_fn_stat()) {
            fn_tap(x, y);
            return;
        }
        /* 点左下角按钮 = 请求音效菜单（menusfx 轮询 MENU_REQ_FLAG 后打开） */
        if (!ui.menu.visible && state == 5 && !MENU_OPEN_FLAG && !MENU_REQ_FLAG &&
            x >= HAMB_X && x < HAMB_X + HAMB_W &&
            y >= HAMB_Y && y < HAMB_Y + HAMB_H) {
            dbg_mark('H');
            menu_open_request();
        }
        /* 点左下角按钮 = 请求音效菜单（由 menusfx 轮询 menu_open 后打开） */
        if (!ui.menu.visible && state == 5 && !MENU_OPEN_FLAG &&
            x >= HAMB_X && x < HAMB_X + HAMB_W &&
            y >= HAMB_Y && y < HAMB_Y + HAMB_H) {
            dbg_mark('H');
            menu_open_request();
        }
        if (ui.menu.visible && (state == 5 || state == 6)) {
            trace_event(state, x, y);
            a7c_look_dbg_v1[1]++;
            a7c_look_dbg_v1[2] = (uint32_t)(ui.menu.selected + 1);

            if (adj.active) {
                if (state == 5) {
                    adj.pending_row = -1;
                    adj.pending_op = -1;
                    int row = -1, op = -1;
                    if (adj_hit(x, y, &row, &op)) {
                        adj.pending_row = row;
                        adj.pending_op = op;
                    }
                } else if (state == 6) {
                    int row = adj.pending_row, op = adj.pending_op;
                    adj.pending_row = -1;
                    adj.pending_op = -1;
                    if (op >= 0) {
                        if (op == 3) {
                            adj_close();
                        } else {
                            if (row >= 0) {
                                adj.sel = row;
                                if (op == 1 || op == 2) {
                                    int lo = (row == 5) ? 1 : (row == 4) ? 0 : -9;
                                    int hi = (row == 5) ? 10 : 9;
                                    adj.v[row] += (op == 1) ? -1 : 1;
                                    if (adj.v[row] < lo) adj.v[row] = lo;
                                    if (adj.v[row] > hi) adj.v[row] = hi;
                                    int rc = lay_apply(ui.menu.sel, adj_pack());
                                    a7c_look_dbg_v1[rc ? 7 : 6]++;
                                }
                            }
                            draw_adjust();
                        }
                    }
                }
            } else if (state == 5) {
                if (x >= PANEL_X0 + PANEL_W) {
                    /* 面板右侧是取景区（2026-12-06 面板搬到左侧后）：**不再**用
                     * 「点它关闭浮层」。那一下同时会被相机当成对焦操作，用户反馈
                     * 「想关浮层结果对焦跑掉了」。现在这里什么都不做，关浮层只走 MENU 键。 */
                    g_pend_tab = -1; g_pend_bar = 0; g_pend_sld = 0; g_pend_row = -1;
                    g_pend_adj = -1; g_pend_btn = 0;
                    return;
                }
                g_pend_tab = hit_tab(x, y);
                g_pend_bar = (g_pend_tab >= 0) ? 0 : hit_bar(x, y);
                /* 微调页：7 行整行二分，命中就不再往下判信息行/按钮 */
                g_pend_adj = (g_pend_tab >= 0 || g_pend_bar) ? -1
                           : (g_tab == 1 ? hit_adj(x, y) : -1);
                g_pend_sld = (g_pend_tab >= 0 || g_pend_bar || g_pend_adj >= 0) ? 0
                           : (g_tab == 1 ? 0 : hit_sld(x, y));
                g_pend_btn = (g_pend_tab >= 0 || g_pend_bar || g_pend_adj >= 0 ||
                              g_pend_sld) ? 0 : hit_btn(x, y);
                g_pend_row = (g_pend_tab >= 0 || g_pend_bar || g_pend_adj >= 0 ||
                              g_pend_sld || g_pend_btn) ? -1 : hit_row(x, y);
                if (g_pend_btn) g_btn_down_ms = now;
            } else if (state == 6) {
                int tab = g_pend_tab, bar = g_pend_bar, sld = g_pend_sld, btn = g_pend_btn, row = g_pend_row;
                int pa = g_pend_adj;
                g_pend_tab = -1; g_pend_bar = 0; g_pend_sld = 0; g_pend_btn = 0;
                g_pend_row = -1; g_pend_adj = -1;
                if (tab >= 0) {
                    if (tab != g_tab) {
                        g_tab = tab;
                        adj.active = 0;      /* 旧微调小窗彻底停用 */
                        dbg_mark(tab == 0 ? 'P' : (tab == 1 ? 'Q' : 'R'));
                        if (tab == 2) { lut_open(); draw(); }
                        else draw();
                    } else {
                        dbg_mark('t');       /* t = 点的是当前页签，无需重绘 */
                    }
                } else if (bar) {
                    if (g_tab == 2) {
                        if (bar == 1) { if (lut.page > 0) { lut.page--; draw(); } }
                        else if ((lut.page + 1) * LOOK_VISIBLE < lut.count + 1) { lut.page++; draw(); }
                    } else {
                        if (bar == 1) { if (ui.menu.page > 0) { ui.menu.page--; draw(); } }
                        else if (ui.menu.page + 1 < look_menu_page_count()) { ui.menu.page++; draw(); }
                    }
                } else if (pa >= 0) {
                    /* 整行二分：点哪行调哪行 */
                    adj_nudge_row(pa / 2, (pa & 1) ? 1 : -1);
                } else if (sld) {
                    if (g_tab == 1) adj_nudge(sld == 1 ? -1 : 1);
                    else if (g_tab == 0) page_move(sld == 1 ? -1 : 1);
                    else {
                        if (sld == 1) { if (lut.page > 0) { lut.page--; draw(); } }
                        else if ((lut.page + 1) * LOOK_VISIBLE < lut.count + 1) { lut.page++; draw(); }
                    }
                } else if (btn) {
                    /* 「重置」分两档：单击只清六项微调（档位不动），
                     * 长按才把档位也回原片。导入页的 1 号是「刷新」，不分档。 */
                    if (btn == 1 && g_tab != 2 && (now - g_btn_down_ms) >= BTN_LONG_MS)
                        btn_action(11);
                    else
                        btn_action(btn);
                } else if (row >= 0) {
                    row_action(row);
                }
            }
        }
    }
}
