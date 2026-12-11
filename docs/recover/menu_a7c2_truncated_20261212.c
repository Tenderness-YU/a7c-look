/* MIT License
 * MenuA7C2.mod v4.0: 1:1 Sony A7 IV / A7C II New Vertical Menu Replica for Sony ILCE-7C FW 2.02.
 *
 * Pixel-matched to authentic Sony A7 IV / A7C II UI:
 * - Pure pitch-black top header (Category Name left, Page X/Y right) & bottom bar ([Dial] Page | [MENU] Close).
 * - Col 1 (x=0..56): Full colored Sony category icon blocks (My Menu Gray, Shooting Red,
 *   Movie/Exp Purple, Playback Blue, Network Green, Setup Yellow, Mods Orange) with crisp vector icons.
 * - Col 2 (x=60..280): Colored numbered square badges [1]..[7] + real A7C group names +
 *   SOLID SONY ORANGE (#FF5500) active highlight bar + bottom scroll triangle.
 * - Col 3 (x=284..636): Matte charcoal (#181818), borderless pure-white rows, SOLID SONY ORANGE
 *   focus bar, zero-flash in-place Option Drawer for all Level-2 popups (fixes OK freeze by sending
 *   full PRESS+REL pair + MT_POPUP_SET_ROW), and clean auto-handoff for full sub-screens (Bluetooth, etc.).
 */
#include <stdint.h>

#define A7C2_MAGIC       0x35433741u /* "A7C5" v5 */
#define A7C2_VIS_FLAG    "/tmp_bt/mlv2/a7c2_vis"

/* ---- 诊断日志 ---- */
static long a7c2_sc3(long n, long a, long b, long c)
{
    register long r0 __asm__("r0") = a;
    register long r1 __asm__("r1") = b;
    register long r2 __asm__("r2") = c;
    register long r7 __asm__("r7") = n;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}
static void a7c2_log(const char *tag, unsigned v)
{
    char b[64];
    int i = 0, k;
    static const char hx[] = "0123456789abcdef";
    long f;
    while (tag[i] && i < 20) { b[i] = tag[i]; i++; }
    b[i++] = ' ';
    b[i++] = '0'; b[i++] = 'x';
    for (k = 7; k >= 0; k--) {
        b[i++] = hx[(v >> (k * 4)) & 0xFu];
    }
    b[i++] = '\n';
    f = a7c2_sc3(5, (long)"/tmp_bt/mods/menu7.log", 0x441, 0644);
    if (f < 0) return;
    a7c2_sc3(4, f, (long)b, (long)i);
    a7c2_sc3(6, f, 0, 0);
}


#define A7C2_MAX_TABS    7
#define A7C2_PAGE_ROWS   7
#define A7C2_SET_ROWS    6
#define A7C2_ICON_PRIMS  6
#define A7C2_PANEL_BYTES 0x200u
#define A7C2_LABEL_BYTES 0x400u

#define HALIGN_LEFT   0x02066025u
#define HALIGN_CENTER 0x02066026u
#define HALIGN_RIGHT  0x02066027u
#define FONT_SONY_CJK 0x02076000u
#define FONT_SONY_ENG 0x02066005u

/* Verified Sony ILCE-7C FW 2.02 libObj.so (ref base 0x05d00000). */
#define LIBOBJ_REF_BASE     0x05d00000u
#define FN_OP_NEW           (LIBOBJ_REF_BASE + 0x00108c41u)
#define FN_EV_CTOR          (LIBOBJ_REF_BASE + 0x008a02e9u)
#define FN_EVMGR_PUSH       (LIBOBJ_REF_BASE + 0x008a1895u)
#ifdef A7C_FW_203
#define FN_EVMGR_SLOT       (LIBOBJ_REF_BASE + 0x0148d210u)
#define FN_VIEW_MGR_SLOT    (LIBOBJ_REF_BASE + 0x0148d34cu)
#else
#define FN_EVMGR_SLOT       (LIBOBJ_REF_BASE + 0x0148d218u)
#define FN_VIEW_MGR_SLOT    (LIBOBJ_REF_BASE + 0x0148d354u)
#endif
#define FN_WIDGET_CTOR      (LIBOBJ_REF_BASE + 0x006138a1u)
#define FN_PANEL_CTOR       (LIBOBJ_REF_BASE + 0x00164271u)
#define FN_LABEL_CTOR       (LIBOBJ_REF_BASE + 0x001159e1u)
#define FN_WIDGET_SET_LAYER (LIBOBJ_REF_BASE + 0x00613801u)
#define FN_WIDGET_SET_POS   (LIBOBJ_REF_BASE + 0x00613751u)
#define FN_WIDGET_SET_COLOR (LIBOBJ_REF_BASE + 0x00613789u)
#define FN_WIDGET_SET_SCALE (LIBOBJ_REF_BASE + 0x006137a5u)
#define FN_PANEL_SET_SIZE   (LIBOBJ_REF_BASE + 0x001646b3u)
#define FN_PANEL_SET_COLOR  (LIBOBJ_REF_BASE + 0x001641a9u)
#define FN_PANEL_SET_ESIZE  (LIBOBJ_REF_BASE + 0x00164697u)
#define FN_PANEL_SET_ECOLOR (LIBOBJ_REF_BASE + 0x00164173u)
#define FN_LABEL_SET_SIZE   (LIBOBJ_REF_BASE + 0x00116021u)
#define FN_LABEL_SET_TEXT   (LIBOBJ_REF_BASE + 0x0011556fu)
#define FN_LABEL_SET_RESID  (LIBOBJ_REF_BASE + 0x001163a5u)
#define FN_LABEL_GET_RESID  (LIBOBJ_REF_BASE + 0x00115553u)
#define FN_LABEL_SET_HALIGN (LIBOBJ_REF_BASE + 0x001155ddu)
#define FN_LABEL_SET_VALIGN (LIBOBJ_REF_BASE + 0x0011572bu)
#define FN_LABEL_SET_FONT   (LIBOBJ_REF_BASE + 0x0011564fu)
#define FN_LAYER_SET_ACTIVE (LIBOBJ_REF_BASE + 0x00615423u)
#define FN_LAYER_SET_CLEAR  (LIBOBJ_REF_BASE + 0x0061544du)
#define FN_WGT_SET_ANIMATE  (LIBOBJ_REF_BASE + 0x0062cc49u)
#define FN_WGT_GET_FCOLOR   (LIBOBJ_REF_BASE + 0x00613795u)  /* Widget::getFilterColor */
#define FN_WGT_ON_ANIMATE   (LIBOBJ_REF_BASE + 0x0062c8ebu)
#define FN_LAYER_MOVE_LAST  (LIBOBJ_REF_BASE + 0x00627629u)
#define FN_ID_GEN           (LIBOBJ_REF_BASE + 0x0063cbfdu)
#define FN_WS_GET_INSTANCE  (LIBOBJ_REF_BASE + 0x00617025u)
#define FN_WS_CREATE_LAYER  (LIBOBJ_REF_BASE + 0x0061723du)
#define FN_WS_GET_LAYER     (LIBOBJ_REF_BASE + 0x00618d49u)
#define FN_WS_DESTROY_LAYER (LIBOBJ_REF_BASE + 0x00618d67u)
#define FN_LABEL_DTOR       (LIBOBJ_REF_BASE + 0x00116411u)
#define FN_PANEL_DTOR       (LIBOBJ_REF_BASE + 0x001641e1u)
#define FN_WIDGET_DTOR      (LIBOBJ_REF_BASE + 0x0061385du)
#define FN_WS_MOUSE_POS     (LIBOBJ_REF_BASE + 0x0061730du)
#define FN_WS_MOUSE_STATE   (LIBOBJ_REF_BASE + 0x00617339u)
#define FN_WGT_LOOKUP       (LIBOBJ_REF_BASE + 0x005f05efu)
#define FN_WGT_INH_MODE     (LIBOBJ_REF_BASE + 0x0062cb0du)
#define FN_WGT_SET_DISP     (LIBOBJ_REF_BASE + 0x001621bdu) /* LayoutableWidgetBase::setDispState(bool) */

/* Verified Sony ILCE-7C FW 2.02 viewUnified2.so (0x155e6000) & CautionConfig.so (0x17000000). */
#define VU2_REF_BASE        0x155e6000u
#define MT_VT_MENU_TAB      (VU2_REF_BASE + 0x00b72540u)
#define MT_VT_VIEW_SETTING  (VU2_REF_BASE + 0x00b15570u)
#define MT_MENU_BINDING     (VU2_REF_BASE + 0x0080090du)
#define MT_MENU_REFRESH     (VU2_REF_BASE + 0x00800ff9u)
#define MT_MENU_REFRESH_TAB (VU2_REF_BASE + 0x00801251u)
#define MT_MENU_MAIN_STATE  (VU2_REF_BASE + 0x007ff9d5u)
#define MT_POPUP_OPEN       (VU2_REF_BASE + 0x007e8fc1u)
#define MT_POPUP_CANCEL     (VU2_REF_BASE + 0x00800db9u)
#define MT_POPUP_UP         (VU2_REF_BASE + 0x00800827u)
#define MT_POPUP_DOWN       (VU2_REF_BASE + 0x00800851u)
#define MT_POPUP_SET_ROW    (VU2_REF_BASE + 0x007ea371u)
#define MT_POPUP_CONFIRM    (VU2_REF_BASE + 0x007e97ebu)
#define MT_POPUP_GET_COUNT  (VU2_REF_BASE + 0x007e9845u)
#define MT_FN_EXISTS        (VU2_REF_BASE + 0x004a487du)

#define CC_REF_BASE         0x17000000u
#define MT_VT_SETTING_NODE  (CC_REF_BASE + 0x00ea8fd8u)
#define MT_NODE_SEL_INDEX   (CC_REF_BASE + 0x00ac753du)
#define MT_NODE_IDX_CHILD   (CC_REF_BASE + 0x00ac74d9u)
#define MT_NODE_SET_SEL_IDX (CC_REF_BASE + 0x00ac7a0fu)

#define KEY_ENTER_PRESS     0x15010042u
#define KEY_ENTER_REL       0x15010041u
#define KEY_UP_PRESS        0x15010052u
#define KEY_UP_REL          0x15010051u
#define KEY_DOWN_PRESS      0x15010062u
#define KEY_DOWN_REL        0x15010061u
#define KEY_RIGHT_PRESS     0x15010072u
#define KEY_RIGHT_REL       0x15010071u
#define KEY_LEFT_PRESS      0x15010082u
#define KEY_LEFT_REL        0x15010081u
#define KEY_WHEEL_CW        0x15010092u
#define KEY_WHEEL_CCW       0x150100a2u
#define KEY_MENU_PRESS      0x150100f2u
#define KEY_MENU_REL        0x150100f1u

enum {
    PNL_BG = 0,
    PNL_COL2_BG = 1,
    PNL_COL3_BG = 2,
    PNL_DIV23 = 3,
    PNL_MORE_DOWN = 4,       /* small white bottom indicator in Col 2 */
    PNL_BTN_CLASSIC = 5,
    PNL_BTN_CLOSE = 6,
    PNL_TAB0 = 7,                                              /* 7..13  (7 colored square icon blocks) */
    PNL_ICON0 = 14,                                            /* 14..55 (7 * 6 = 42 crisp white icon primitives) */
    PNL_PAGE0 = PNL_ICON0 + A7C2_MAX_TABS * A7C2_ICON_PRIMS,   /* 56..62 (7 page rows) */
    PNL_PBADGE0 = PNL_PAGE0 + A7C2_PAGE_ROWS,                  /* 63..69 (7 colored numbered badges [1]..[7]) */
    PNL_ROW0 = PNL_PBADGE0 + A7C2_PAGE_ROWS,                   /* 70..75 (6 setting/option rows) */
    A7C2_NUM_PANELS = PNL_ROW0 + A7C2_SET_ROWS                 /* 76 total panels */
};

enum {
    LBL_TOP_CAT = 0,         /* Top-left: "Shooting" / "Exposure/Color" / etc. */
    LBL_TOP_CNT = 1,         /* Top-right: "2/14" */
    LBL_BOT_CLASSIC = 2,     /* Bottom-left: "Classic" or "< Back" */
    LBL_BOT_CLOSE = 3,       /* Bottom-right: "\u5173\u95ed\u83dc\u5355" */
    LBL_PNUM0 = 4,           /* 4..10  (7 badge numbers "1".."14") */
    LBL_PAGE0 = 11,          /* 11..17 (7 real Sony group names) */
    LBL_ROW_NAME0 = 18,      /* 18..23 (6 setting/option names) */
    LBL_ROW_VAL0 = 24,       /* 24..29 (6 setting values / active mark) */
    A7C2_NUM_LABELS = 30
};

#define HIT_NONE        -1
#define HIT_BTN_CLASSIC -2
#define HIT_BTN_CLOSE   -3
#define HIT_TAB_BASE    100
#define HIT_PAGE_BASE   200
#define HIT_ROW_BASE    300

typedef void (*ctor_fn)(void *);
typedef void (*unary_fn)(void *);
typedef void (*bool_fn)(void *, int);
typedef void (*layer_id_fn)(void *, const uint32_t *);
typedef void (*vec2_fn)(void *, const float *);
typedef void (*size_fn)(void *, float, float);
typedef void (*text_fn)(void *, const char *);
typedef void (*u32_fn)(void *, uint32_t);
typedef uint32_t (*get_u32_fn)(void *);
typedef void (*color_fn)(void *, const unsigned char *);
typedef uint32_t (*id_fn)(const char *);
typedef void *(*ws_inst_fn)(void);
typedef void *(*create_layer_fn)(void *, const uint32_t *);
typedef void (*mouse_pos_fn)(const void *, unsigned char, short *, short *);
typedef int (*mouse_state_fn)(const void *, unsigned char, unsigned char);

extern uint32_t a7c2_orig_evq_push(void *queue, void *ev);

struct a7c2_timespec {
    long tv_sec;
    long tv_nsec;
};

struct a7c2_state {
    uint32_t magic;
    int32_t  attached;
    int32_t  visible;
    int32_t  classic_bypass;
    uint32_t tid;
    uint32_t last_tick_ms;
    uint32_t cooldown_until;
    uint32_t pass_key;
    uint32_t pass_id;
    uint32_t pass_until_ms;
    uint32_t hidden_menu;     /* Non-zero while Sony's old PAS_MenuListTab is shifted offscreen */
    int32_t  focus_col;       /* 0 = Col1 Icons, 1 = Col2 Groups, 2 = Col3 Settings, 3 = Option Drawer */
    int32_t  pending_v;
    int32_t  pending_h;
    uint32_t pending_ok;
    uint32_t refresh_at_ms;   /* 设置变更后延时重绘：让标签重新读原生值 */
    uint32_t hideagain_at_ms; /* 临时把原生移回屏幕后，再移出去 */
    uint32_t refill_left;     /* 剩余补刷新次数 */
    uint32_t refill_at_ms;
    uint32_t enter_rel_at_ms;  /* 触摸确认后补投 ENTER 释放 */
    uint32_t reopen_at_ms;     /* 触摸确认后自动重开菜单 */
    uint32_t reopen2_at_ms;
    uint32_t keep_open_until;  /* 确认后若菜单被原生关掉，自动重开 */
    uint32_t keep_stage;
    uint32_t keep_retry_ms;
    uint32_t sfx_page;   /* 1 = 快门音小列表展开 */
    uint32_t sfx_muted;  /* 缓存：静音文件存在 */
    uint32_t sfx_has_sd; /* 缓存：选择了 SD 文件 */
    uint32_t sfx_vol;    /* 缓存：0/1/2 */
    uint32_t sfx_dirty;  /* 需要刷新缓存 */
    uint32_t last_vres[6];     /* 探针：每行值对象上次的 resid */
    uint32_t dump_cnt;         /* 结构转储次数（限次） */
    uint32_t dump_last_page;
    uint32_t dump_last_tab;
    uint32_t pending_menu;
    uint32_t last_mode;       /* 1 = main, 2 = popup */
    uint32_t last_tab;
    uint32_t last_page;
    uint32_t last_row;
    uint32_t last_pages_cnt;
    uint32_t last_rows_cnt;
    uint32_t last_pop_top;
    uint32_t last_pop_sel;
    uint32_t last_pop_tot;
    int32_t  last_focus_col;
    int32_t  in_sub;          /* 0 = normal, 1 = waiting 70ms to see popup vs sub-screen, 2 = hidden for sub-screen */
    uint32_t sub_enter_ms;
    uint32_t sub_orig_val;
    uint32_t sub_resume_ms;
    uint32_t grace_until_ms;   /* 模式短暂丢失时的宽限（避免切页签闪原生）*/
    int32_t  page_scroll;
    int32_t  pressed_hit;
    uint32_t touching;
    int32_t  touch_hit;
    uint32_t touch_cancelled;
    uint32_t last_touch_state;
    uint32_t drag_mode;
    int32_t  drag_x0;
    int32_t  drag_y0;
    int32_t  drag_last_y;
    int32_t  drag_accum;
    void    *system;
    void    *layer;
    void    *ticker_layer;
    uint32_t layer_id;
    uint32_t ticker_layer_id;
    uintptr_t orig_ticker_vptr;
    uintptr_t vtable[42];
    uint8_t  panels[A7C2_NUM_PANELS][A7C2_PANEL_BYTES];
    uint8_t  ticker_buf[A7C2_PANEL_BYTES];
    uint8_t  labels[A7C2_NUM_LABELS][A7C2_LABEL_BYTES];
    char     top_cnt[16];
    char     pnum_txt[A7C2_PAGE_ROWS][4];
    char     page_fb[A7C2_PAGE_ROWS][20];
};

_Static_assert(sizeof(struct a7c2_state) <= 81920u, "a7c2_state fits --bss 81920");

extern uint8_t __smod_bss[] __attribute__((visibility("hidden")));
#define A7C2_STATE ((volatile struct a7c2_state *)__smod_bss)

/* Authentic Sony A7 IV / A7C II exact pitch-black & Sony-Orange palette (matched to Photo 2!) */
static const unsigned char C_TRANSPARENT[4] = {  0,   0,   0,   0};
static const unsigned char C_BLACK[4]       = {  0,   0,   0, 255};
static const unsigned char C_COL2_BG[4]     = { 16,  16,  18, 255};
static const unsigned char C_COL3_BG[4]     = { 24,  24,  26, 255};
static const unsigned char C_DIV[4]         = { 48,  48,  52, 255};
static const unsigned char C_SONY_ORANGE[4] = {240,  94,  18, 255}; /* Exact Sony A7 IV / A7C II focus bar! */
static const unsigned char C_ROW_SEL[4]     = { 46,  46,  52, 255}; /* Selected but unfocused column */
static const unsigned char C_ROW_PRESS[4]   = { 72,  72,  80, 255};
static const unsigned char C_BTN_EDGE[4]    = {110, 110, 118, 255};
static const unsigned char C_WHITE[4]       = {255, 255, 255, 255};
static const unsigned char C_SOFT[4]        = {220, 222, 228, 255};
static const unsigned char C_DIM[4]         = {120, 122, 130, 255};
static const unsigned char C_VAL[4]         = {180, 220, 255, 255};

/* Authentic Sony A7 IV / A7C II vertical rail order -> real A7C tabs (1..7) */
const uint8_t RAIL_TO_TAB[A7C2_MAX_TABS] = { 6u, 1u, 2u, 4u, 3u, 5u, 7u };

/* Active (bright) & Idle (deep-tinted) Sony A7 IV / A7C II category square colors */
static const unsigned char C_RAIL_BRIGHT[A7C2_MAX_TABS][4] = {
    { 92,  96, 104, 255}, /* 0: My Menu (Gray) */
    {228,  56,  38, 255}, /* 1: Shooting (Sony Red) */
    {132,  56, 178, 255}, /* 2: Exposure/Movie (Sony Purple) */
    { 36, 108, 212, 255}, /* 3: Playback (Sony Blue) */
    { 32, 146,  92, 255}, /* 4: Network (Sony Green) */
    {196, 144,  24, 255}, /* 5: Setup (Sony Gold/Yellow) */
    {236, 102,  24, 255}  /* 6: Mods (Sony Orange) */
};

static const unsigned char C_RAIL_IDLE[A7C2_MAX_TABS][4] = {
    { 24,  24,  26, 255}, /* 0: My Menu */
    { 54,  18,  16, 255}, /* 1: Shooting */
    { 40,  18,  56, 255}, /* 2: Exposure/Movie */
    { 16,  32,  62, 255}, /* 3: Playback */
    { 14,  44,  28, 255}, /* 4: Network */
    { 56,  42,  12, 255}, /* 5: Setup */
    { 56,  28,  12, 255}  /* 6: Mods */
};

static const char RAIL_TITLES[A7C2_MAX_TABS][16] = {
    "\u6211\u7684\u83dc\u5355", "\u62cd\u6444", "\u66dd\u5149/\u89c6\u9891", "\u56de\u653e", "\u7f51\u7edc", "\u8bbe\u7f6e", "\u63d2\u4ef6"
};

/* Real Sony A7C FW 2.02 group names for Col 2 (replaces "Page 01..14" with real Sony names!) */
static const char T1_NAMES[14][18] = {
    "\u5f71\u50cf\u8d28\u91cf1", "\u5f71\u50cf\u8d28\u91cf2", "\u6a21\u5f0f/\u9a71\u52a8", "\u9a71\u52a8/\u95f4\u9694",
    "\u5bf9\u71261", "\u5bf9\u71262", "\u9762\u90e8/\u773c\u90e8", "\u66dd\u51491", "\u66dd\u51492", "\u66dd\u51493",
    "\u95ea\u5149\u706f", "\u8272\u5f69/\u767d\u5e73\u8861", "\u5bf9\u7126\u8f85\u52a9", "\u62cd\u6444\u8f85\u52a9"
};
static const char T2_NAMES[10][18] = {
    "\u89c6\u98911", "\u89c6\u98912", "\u89c6\u98913", "\u5feb\u95e8/\u9632\u6296",
    "\u53d8\u7126", "\u663e\u793a/\u56de\u770b1", "\u663e\u793a/\u56de\u770b2",
    "\u81ea\u5b9a\u64cd\u4f5c1", "\u81ea\u5b9a\u64cd\u4f5c2", "\u81ea\u5b9a\u64cd\u4f5c3"
};
static const char T3_NAMES[4][18] = {
    "\u624b\u673a/\u7535\u8111", "\u84dd\u7259/Wi-Fi", "\u7f51\u7edc3", "\u7f51\u7edc4"
};
static const char T4_NAMES[4][18] = {
    "\u56de\u653e1", "\u56de\u653e2", "\u56de\u653e3", "\u56de\u653e4"
};
static const char T5_NAMES[7][18] = {
    "\u4eae\u5ea6/\u663e\u793a", "\u7535\u6e90/\u97f3\u9891", "USB/HDMI", "\u89e6\u6478/\u8f6c\u76d8",
    "\u5b58\u50a8/\u683c\u5f0f\u5316", "\u6587\u4ef6/\u6587\u4ef6\u5939", "\u65f6\u949f/\u7248\u672c"
};

static const char *get_real_group_name(uint32_t tab1, uint32_t page0, char *fb) {
    if (tab1 == 1u && page0 < 14u) return T1_NAMES[page0];
    if (tab1 == 2u && page0 < 10u) return T2_NAMES[page0];
    if (tab1 == 3u && page0 < 4u)  return T3_NAMES[page0];
    if (tab1 == 4u && page0 < 4u)  return T4_NAMES[page0];
    if (tab1 == 5u && page0 < 7u)  return T5_NAMES[page0];
    if (tab1 == 6u) {
        fb[0] = 'M'; fb[1] = 'y'; fb[2] = ' '; fb[3] = 'M'; fb[4] = 'e'; fb[5] = 'n'; fb[6] = 'u'; fb[7] = ' ';
        fb[8] = (char)('1' + (page0 < 9u ? page0 : 8u)); fb[9] = '\0';
        return fb;
    }
    fb[0] = 'P'; fb[1] = 'a'; fb[2] = 'g'; fb[3] = 'e'; fb[4] = ' ';
    uint32_t n = page0 + 1u;
    if (n >= 10u) { fb[5] = '1'; fb[6] = (char)('0' + (n - 10u)); fb[7] = '\0'; }
    else { fb[5] = (char)('0' + n); fb[6] = '\0'; }
    return fb;
}

static uint32_t tab_to_rail(uint32_t tab1) {
    for (uint32_t i = 0; i < A7C2_MAX_TABS; i++) {
        if (RAIL_TO_TAB[i] == tab1) return i;
    }
    return 1u;
}

static inline long sc3(long nr, long a0, long a1, long a2) {
    register long r0 __asm__("r0") = a0;
    register long r1 __asm__("r1") = a1;
    register long r2 __asm__("r2") = a2;
    register long r7 __asm__("r7") = nr;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory", "cc");
    return r0;
}

static uint32_t current_tid(void) { return (uint32_t)sc3(224, 0, 0, 0); }

static uint32_t now_ms(void) {
    struct a7c2_timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = 0;
    if (sc3(263, 1, (long)&ts, 0) != 0) return 0u;
    uint32_t sec_ms = (uint32_t)ts.tv_sec * 1000u;
    uint32_t nsec_ms = (uint32_t)(((uint64_t)(uint32_t)ts.tv_nsec * 4295ull) >> 32);
    return sec_ms + nsec_ms;
}

static void a7c2_set_vis_flag(int vis) {
    if (vis) {
        long fd = sc3(5, (long)A7C2_VIS_FLAG, 577, 0644);
        if (fd >= 0) sc3(6, fd, 0, 0);
    } else {
        sc3(10, (long)A7C2_VIS_FLAG, 0, 0);
    }
}

static void a7c2_memset(void *dst, uint8_t v, uint32_t n) {
    uint8_t *p = (uint8_t *)dst;
    while (n--) *p++ = v;
}

static void a7c2_memcpy(void *dst, const void *src, uint32_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    while (n--) *d++ = *s++;
}

static uint32_t rd32(uint32_t addr, unsigned off) { return *(const volatile uint32_t *)(addr + off); }
static unsigned rd8(uint32_t addr, unsigned off) { return *(const volatile uint8_t *)(addr + off); }

static int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static int str_append(char *dst, int pos, int cap, const char *src) {
    while (*src && pos < cap - 1) dst[pos++] = *src++;
    dst[pos] = '\0';
    return pos;
}

static int uint_append(char *dst, int pos, int cap, uint32_t v, int pad2) {
    char tmp[12];
    int n = 0;
    if (v == 0u) {
        tmp[n++] = '0';
    } else {
        while (v > 0u && n < 11) {
            uint32_t q = 0u;
            while (v >= 10u) { v -= 10u; q++; }
            tmp[n++] = (char)('0' + v);
            v = q;
        }
    }
    if (pad2 && n == 1 && pos < cap - 1) dst[pos++] = '0';
    while (n > 0 && pos < cap - 1) dst[pos++] = tmp[--n];
    dst[pos] = '\0';
    return pos;
}

/* Send single native key event with 120ms pass-through window so multi-hop EventQueue::push never swallows it! */
static void push_key_native(volatile struct a7c2_state *s, uint32_t event_id) {
    uint32_t mgr = rd32(FN_EVMGR_SLOT, 0u);
    if (!mgr || !event_id) return;
    s->pass_id = event_id;
    s->pass_until_ms = now_ms() + 120u;
    s->pass_key = 1u;
    void *ev = ((void *(*)(uint32_t))FN_OP_NEW)(16u);
    if (ev) {
        ((void (*)(void *, uint32_t, uint8_t, uint8_t))FN_EV_CTOR)(ev, event_id, 4u, 1u);
        ((void (*)(uint32_t, void *, uint32_t))FN_EVMGR_PUSH)(mgr, ev, 1u);
    }
    s->pass_key = 0u;
}

static void sync_refresh_rows(uint32_t menu) {
    ((void (*)(uint32_t))MT_MENU_BINDING)(menu);
    ((void (*)(uint32_t, uint32_t))MT_MENU_REFRESH)(menu, 0u);
}

static void sync_refresh_full(uint32_t menu) {
    ((void (*)(uint32_t))MT_MENU_BINDING)(menu);
    ((void (*)(uint32_t))MT_MENU_REFRESH_TAB)(menu);
    ((void (*)(uint32_t, uint32_t))MT_MENU_REFRESH)(menu, 0u);
}

static uint32_t find_setting_menu_view(uint32_t menu) {
    uint32_t vid = rd32(menu, 0x14cu);
    uint32_t vm = rd32(FN_VIEW_MGR_SLOT, 0u);
    if (!vm) return 0u;
    int cnt = (int)rd32(vm, 0u);
    uint32_t entries = rd32(vm, 0x20u);
    if (!entries || cnt <= 0 || cnt > 128) return 0u;
    for (int i = 0; i < cnt; i++) {
        uint32_t ent = entries + (uint32_t)i * 16u;
        uint32_t vwrap = rd32(ent, 4u);
        if (!vwrap || rd32(ent, 8u) != vid) continue;
        if (rd32(vwrap, 0u) == MT_VT_VIEW_SETTING) return vwrap;
        uint32_t inner = rd32(vwrap, 0x18u);
        if (inner && rd32(inner, 0u) == MT_VT_VIEW_SETTING) return inner;
    }
    return 0u;
}

static uint32_t lookup_live_menu(volatile struct a7c2_state *s) {
    uint32_t err = ~0u;
    uint32_t (*lookup)(uint32_t, uint32_t, uint32_t, uint32_t *) = (void *)FN_WGT_LOOKUP;
    uint32_t menu = lookup(0xaadca2c7u, 0xdfdc8dddu, 0xa056f604u, &err);
    if (err || !menu || rd32(menu, 0u) != MT_VT_MENU_TAB || rd32(menu, 0x1cu) != menu) return 0u;
    if (rd8(menu, 0x21u) != 2u) return 0u;
    if (!s || s->hidden_menu != menu) {
        int (*inh_mode)(uint32_t) = (void *)FN_WGT_INH_MODE;
        if (inh_mode(menu) > 2) return 0u;
    }
    return menu;
}

/* 把某一页 6 行的关键字段转储到 menu7.log，用于对比"禁用项"与"可用项"的差异 */
static void dump_page_rows(uint32_t menu, uint32_t rows)
{
    for (uint32_t r = 0; r < 6u && r < rows; r++) {
        uint32_t btn = menu + 0x9350u + r * 0x1118u;
        for (uint32_t off = 0u; off <= 0x3cu; off += 4u) {
            a7c2_log("D", btn + off - menu);      /* 记录偏移 */
            a7c2_log("DV", rd32(btn, off));
        }
        a7c2_log("D7", rd32(btn, 0x7c0u));
        a7c2_log("D7a", rd32(btn, 0x7c4u));
        a7c2_log("D7b", rd32(btn, 0x7c8u));
        {   /* 取名字标签与值标签的 FilterColor（禁用项通常被染灰） */
            uint32_t lname = rd32(btn, 0x7c8u);
            uint32_t lval  = rd32(btn, 0xb60u);
            if ((lname >> 20) == (menu >> 20) || 1) {
                a7c2_log("CN", ((uint32_t (*)(const void *))FN_WGT_GET_FCOLOR)((void *)lname));
                a7c2_log("CV", ((uint32_t (*)(const void *))FN_WGT_GET_FCOLOR)((void *)lval));
            }
        }
        a7c2_log("DB", rd32(btn, 0xb58u));
        a7c2_log("DBa", rd32(btn, 0xb5cu));
        a7c2_log("DBb", rd32(btn, 0xb60u));
        a7c2_log("DE", rd32(btn, 0x110cu));
        a7c2_log("DF", rd32(btn, 0x1110u));
        a7c2_log("DG", rd32(btn, 0x1114u));
    }
}

static void a7c2_hide_old_menu(volatile struct a7c2_state *s, uint32_t menu, int hide) {
    if (hide) {
        if (menu) {
            const float off[2] = {-2000.0f, 0.0f};
            ((vec2_fn)FN_WIDGET_SET_POS)((void *)menu, off);
            s->hidden_menu = menu;
        }
    } else if (s->hidden_menu) {
        uint32_t cur = lookup_live_menu(s);
        if (cur == s->hidden_menu) {
            const float home[2] = {0.0f, 0.0f};
            ((vec2_fn)FN_WIDGET_SET_POS)((void *)cur, home);
        }
        s->hidden_menu = 0u;
    }
}

static uint32_t detect_menu_mode(volatile struct a7c2_state *s, uint32_t *out_menu) {
    int (*fn_exists)(void) = (void *)MT_FN_EXISTS;
    if (fn_exists()) return 0u;
    uint32_t menu = lookup_live_menu(s);
    if (!menu) return 0u;
    if (out_menu) *out_menu = menu;
    int (*popup_open)(uint32_t) = (void *)MT_POPUP_OPEN;
    if (popup_open(menu + 0xfb20u)) return 2u;
    int (*main_state)(uint32_t) = (void *)MT_MENU_MAIN_STATE;
    if (main_state(menu)) return 1u;
    /* Mods（第 7 页）是 mlv2 造的假页，main_state 不认 → 单独判一次 */
    {
        uint32_t root7 = rd32(menu, 0x186acu);
        int (*sel_idx)(uint32_t, unsigned *) = (void *)MT_NODE_SEL_INDEX;
        unsigned tsel = 0u;
        if (root7 && sel_idx(root7, &tsel) == 1 && tsel == 7u) return 1u;
    }
    return 0u;
}

/* ---- Thread-safe Input-thread D-Pad & Wheel Interceptor ---- */
uint32_t a7c2_evq_push_hook(void *queue, void *ev) {
    volatile struct a7c2_state *s = A7C2_STATE;
    if (s->magic == A7C2_MAGIC && ev && !s->pass_key) {
        uint32_t id = *(const volatile uint32_t *)((uintptr_t)ev + 4u);
        if (s->pass_id && id == s->pass_id) {
            if ((int32_t)(now_ms() - s->pass_until_ms) < 0) {
                return a7c2_orig_evq_push(queue, ev);
            }
            s->pass_id = 0u;
        }
        if (s->in_sub == 2 && !s->visible) {
            if (id == KEY_MENU_PRESS) s->sub_resume_ms = 1u;
            return a7c2_orig_evq_push(queue, ev);
        }
        if (s->visible) {
            if (id == KEY_DOWN_PRESS || id == KEY_WHEEL_CW) { s->pending_v++; return 0u; }
            if (id == KEY_UP_PRESS || id == KEY_WHEEL_CCW)  { s->pending_v--; return 0u; }
            if (id == KEY_RIGHT_PRESS)                      { s->pending_h++; return 0u; }
            if (id == KEY_LEFT_PRESS)                       { s->pending_h--; return 0u; }
            if (id == KEY_ENTER_PRESS)                      { s->pending_ok = 1u; return 0u; }
            if (id == KEY_MENU_PRESS)                       { s->pending_menu = 1u; return 0u; }
            if (id == KEY_UP_REL || id == KEY_DOWN_REL ||
                id == KEY_LEFT_REL || id == KEY_RIGHT_REL ||
                id == KEY_ENTER_REL || id == KEY_MENU_REL)  { return 0u; }
        }
    }
    return a7c2_orig_evq_push(queue, ev);
}

/* ---- Widget helpers ---- */
static void place_panel(void *w, int x, int y, int width, int height) {
    const float xy[2] = {(float)x, (float)y};
    ((vec2_fn)FN_WIDGET_SET_POS)(w, xy);
    ((size_fn)FN_PANEL_SET_SIZE)(w, (float)width, (float)height);
}

static void style_panel(void *w, const unsigned char *fill, const unsigned char *edge, float ew) {
    ((color_fn)FN_PANEL_SET_COLOR)(w, fill);
    ((size_fn)FN_PANEL_SET_ESIZE)(w, ew, ew);
    if (edge) ((color_fn)FN_PANEL_SET_ECOLOR)(w, edge);
}

static void place_label_scaled(void *w, int x, int y, int width, int height,
                               float scale, float inv_scale, const unsigned char *tint) {
    const float xy[2] = {(float)x, (float)y};
    const float sc[2] = {scale, scale};
    ((vec2_fn)FN_WIDGET_SET_POS)(w, xy);
    ((size_fn)FN_LABEL_SET_SIZE)(w, (float)width * inv_scale, (float)height * inv_scale);
    ((vec2_fn)FN_WIDGET_SET_SCALE)(w, sc);
    if (tint) ((color_fn)FN_WIDGET_SET_COLOR)(w, tint);
}

static void init_panel(void *buf, uint32_t layer_id) {
    a7c2_memset(buf, 0, A7C2_PANEL_BYTES);
    ((ctor_fn)FN_PANEL_CTOR)(buf);
    ((layer_id_fn)FN_WIDGET_SET_LAYER)(buf, &layer_id);
}

static void init_label(void *buf, uint32_t layer_id, uint32_t halign) {
    a7c2_memset(buf, 0, A7C2_LABEL_BYTES);
    ((ctor_fn)FN_LABEL_CTOR)(buf);
    uint32_t attrs[6] = {
        FONT_SONY_CJK, 0x0207a00fu, 0x0207a000u, halign, 0x02076002u, 0xffffffffu
    };
    a7c2_memcpy((uint8_t *)buf + 0x2b4u, attrs, sizeof(attrs));
    ((u32_fn)FN_LABEL_SET_FONT)(buf, FONT_SONY_CJK);
    if (!*(void *const *)((const uint8_t *)buf + 0x1f4u)) {
        attrs[0] = FONT_SONY_ENG;
        a7c2_memcpy((uint8_t *)buf + 0x2b4u, attrs, sizeof(attrs));
        ((u32_fn)FN_LABEL_SET_FONT)(buf, FONT_SONY_ENG);
    }
    ((u32_fn)FN_LABEL_SET_HALIGN)(buf, halign);
    ((u32_fn)FN_LABEL_SET_VALIGN)(buf, 0x02066029u);
    ((layer_id_fn)FN_WIDGET_SET_LAYER)(buf, &layer_id);
}

static void set_label_from_src(void *dst_lbl, void *src_lbl) {
    uint32_t rid = ((get_u32_fn)FN_LABEL_GET_RESID)(src_lbl);
    if (rid != 0xffffffffu && rid != 0u) {
        ((u32_fn)FN_LABEL_SET_RESID)(dst_lbl, rid);
    } else {
        ((text_fn)FN_LABEL_SET_TEXT)(dst_lbl, "");
    }
}

/* Crisp 6-primitive Sony A7 IV / A7C II white vector icons inside each colored square block (x=8..58, y..y+52) */
static void draw_rail_icon(volatile struct a7c2_state *s, uint32_t slot, int y, const unsigned char *bg) {
    void *p[A7C2_ICON_PRIMS];
    for (uint32_t k = 0; k < A7C2_ICON_PRIMS; k++) {
        p[k] = (void *)s->panels[PNL_ICON0 + slot * A7C2_ICON_PRIMS + k];
        place_panel(p[k], -100, 0, 1, 1);
    }
    int cx = 48, cy = y + 26;
    if (slot == 0u) {
        /* My Menu: Crisp 5-point Star silhouette */
        place_panel(p[0], cx - 2,  cy - 12, 4,  8);   style_panel(p[0], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[1], cx - 12, cy - 4,  24, 4);   style_panel(p[1], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[2], cx - 7,  cy,      14, 5);   style_panel(p[2], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[3], cx - 9,  cy + 4,  6,  7);   style_panel(p[3], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[4], cx + 3,  cy + 4,  6,  7);   style_panel(p[4], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[5], cx - 3,  cy - 2,  6,  4);   style_panel(p[5], bg, C_TRANSPARENT, 0.0f);
    } else if (slot == 1u) {
        /* Shooting: Sony Camera Outline + Viewfinder + Lens Ring + Movie Corner Badge (Photo 2!) */
        place_panel(p[0], cx - 14, cy - 8,  26, 17);  style_panel(p[0], bg, C_WHITE, 2.0f);
        place_panel(p[1], cx - 6,  cy - 12, 10, 5);   style_panel(p[1], bg, C_WHITE, 2.0f);
        place_panel(p[2], cx - 6,  cy - 4,  10, 10);  style_panel(p[2], bg, C_WHITE, 2.0f);
        place_panel(p[3], cx + 5,  cy + 3,  10, 9);   style_panel(p[3], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[4], cx + 7,  cy + 5,  6,  5);   style_panel(p[4], bg, C_TRANSPARENT, 0.0f);
    } else if (slot == 2u) {
        /* Exposure / Movie: Sony +/- Box (Photo 2!) */
        place_panel(p[0], cx - 13, cy - 10, 26, 20);  style_panel(p[0], bg, C_WHITE, 2.0f);
        place_panel(p[1], cx - 10, cy - 5,  8,  2);   style_panel(p[1], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[2], cx - 7,  cy - 8,  2,  8);   style_panel(p[2], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[3], cx + 2,  cy + 3,  8,  2);   style_panel(p[3], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[4], cx - 2,  cy - 5,  2,  10);  style_panel(p[4], C_WHITE, C_TRANSPARENT, 0.0f);
    } else if (slot == 3u) {
        /* Playback: Crisp 16:9 Frame + Tapered Right-Pointing Play Triangle (Photo 2!) */
        place_panel(p[0], cx - 14, cy - 10, 28, 20);  style_panel(p[0], bg, C_WHITE, 2.0f);
        place_panel(p[1], cx - 5,  cy - 6,  3,  12);  style_panel(p[1], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[2], cx - 2,  cy - 4,  3,  8);   style_panel(p[2], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[3], cx + 1,  cy - 2,  3,  4);   style_panel(p[3], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[4], cx + 4,  cy - 1,  2,  2);   style_panel(p[4], C_WHITE, C_TRANSPARENT, 0.0f);
    } else if (slot == 4u) {
        /* Network: Crisp Sony Globe with Equator + Meridian + Parallels (Photo 2!) */
        place_panel(p[0], cx - 11, cy - 11, 22, 22);  style_panel(p[0], bg, C_WHITE, 2.0f);
        place_panel(p[1], cx - 5,  cy - 11, 10, 22);  style_panel(p[1], bg, C_WHITE, 2.0f);
        place_panel(p[2], cx - 11, cy - 1,  22, 2);   style_panel(p[2], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[3], cx - 11, cy - 6,  22, 2);   style_panel(p[3], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[4], cx - 11, cy + 4,  22, 2);   style_panel(p[4], C_WHITE, C_TRANSPARENT, 0.0f);
    } else if (slot == 5u) {
        /* Setup: Crisp Sony Toolbox Briefcase with Handle + Lid Seam + Center Clasp (Photo 2!) */
        place_panel(p[0], cx - 14, cy - 6,  28, 17);  style_panel(p[0], bg, C_WHITE, 2.0f);
        place_panel(p[1], cx - 6,  cy - 11, 12, 6);   style_panel(p[1], bg, C_WHITE, 2.0f);
        place_panel(p[2], cx - 14, cy,      28, 2);   style_panel(p[2], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[3], cx - 3,  cy - 2,  6,  6);   style_panel(p[3], C_WHITE, C_TRANSPARENT, 0.0f);
    } else {
        /* Mods: Crisp 2x2 Plugin Grid */
        place_panel(p[0], cx - 10, cy - 10, 9,  9);   style_panel(p[0], C_WHITE, C_TRANSPARENT, 0.0f);
        place_panel(p[1], cx + 1,  cy - 10, 9,  9);   style_panel(p[1], bg, C_WHITE, 2.0f);
        place_panel(p[2], cx - 10, cy + 1,  9,  9);   style_panel(p[2], bg, C_WHITE, 2.0f);
        place_panel(p[3], cx + 1,  cy + 1,  9,  9);   style_panel(p[3], C_WHITE, C_TRANSPARENT, 0.0f);
    }
}

static void a7c2_sync_page_scroll(volatile struct a7c2_state *s, uint32_t page_sel, uint32_t pages) {
    int32_t p0 = (int32_t)page_sel - 1;
    int32_t max_top = ((int32_t)pages > A7C2_PAGE_ROWS) ? ((int32_t)pages - A7C2_PAGE_ROWS) : 0;
    if (p0 < s->page_scroll) s->page_scroll = p0;
    if (p0 >= s->page_scroll + A7C2_PAGE_ROWS) s->page_scroll = p0 - A7C2_PAGE_ROWS + 1;
    s->page_scroll = clamp_i32(s->page_scroll, 0, max_top);
}

/* ---- Render Pixel-Matched 1:1 Sony A7 IV / A7C II Menu (Photo 2!) ---- */
__attribute__((noinline))
/* 快门音控制（实现见文件后部） */
#define SFX_OFF_F   "/tmp/jiritsu/sfx_off"
static int  sfx_file_exists(const char *p);
static int  sfx_read_cur(char *out, int cap);
static void sfx_set_vol(int lv);
static int  sfx_get_vol(void);
static void sfx_write_cur(const char *nm);
static void sfx_cycle(void);

static void a7c2_draw(volatile struct a7c2_state *s, uint32_t mode, uint32_t menu, uint32_t root,
                      uint32_t tab_sel, uint32_t page_sel, uint32_t pages,
                      uint32_t row_sel, uint32_t rows) {
    uint32_t tabs = rd32(root, 8u);
    if (tabs > A7C2_MAX_TABS) tabs = A7C2_MAX_TABS;
    uint32_t r_sel = tab_to_rail(tab_sel);
    const unsigned char *acc = C_RAIL_BRIGHT[r_sel];
    int in_pop = (mode == 2u);
    int fcol = in_pop ? 3 : (int)s->focus_col;

    /* Pure Pitch-Black Shell + Matte Dark Col 2 & Col 3 (widened Col 1 for effortless thumb touch!) */
    place_panel((void *)s->panels[PNL_BG], 0, 0, 640, 480);
    style_panel((void *)s->panels[PNL_BG], C_BLACK, C_TRANSPARENT, 0.0f);
    place_panel((void *)s->panels[PNL_COL2_BG], 90, 46, 204, 376);
    style_panel((void *)s->panels[PNL_COL2_BG], C_COL2_BG, C_TRANSPARENT, 0.0f);
    place_panel((void *)s->panels[PNL_COL3_BG], 295, 46, 339, 376);
    style_panel((void *)s->panels[PNL_COL3_BG], C_COL3_BG, C_TRANSPARENT, 0.0f);
    place_panel((void *)s->panels[PNL_DIV23], 294, 46, 1, 376);
    style_panel((void *)s->panels[PNL_DIV23], C_DIV, C_TRANSPARENT, 0.0f);

    /* ---- Top Bar (Pure Black: Category Title left, Page X/Y right) ---- */
    place_label_scaled((void *)s->labels[LBL_TOP_CAT], 12, 8, 360, 32, 0.88f, 1.136f, C_WHITE);
    if (in_pop) {
        uint32_t cur_btn = menu + 0x9350u + (row_sel > 0u ? (row_sel - 1u) : 0u) * 0x1118u;
        set_label_from_src((void *)s->labels[LBL_TOP_CAT], (void *)(cur_btn + 0x7c8u));
    } else {
        ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_TOP_CAT], RAIL_TITLES[r_sel]);
    }

    char *cnt = (char *)s->top_cnt;
    int cp = uint_append(cnt, 0, 16, page_sel, 0);
    cp = str_append(cnt, cp, 16, "/");
    uint_append(cnt, cp, 16, pages, 0);
    place_label_scaled((void *)s->labels[LBL_TOP_CNT], 500, 8, 128, 32, 0.88f, 1.136f, C_WHITE);
    ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_TOP_CNT], cnt);

    /* ---- Bottom Bar (Authentic Sony A7 IV / A7C II: [Classic / < Back] | [MENU Close]) ---- */
    place_panel((void *)s->panels[PNL_BTN_CLASSIC], 12, 434, 114, 34);
    style_panel((void *)s->panels[PNL_BTN_CLASSIC],
                s->pressed_hit == HIT_BTN_CLASSIC ? C_ROW_PRESS : C_BLACK, C_BTN_EDGE, 1.0f);
    place_label_scaled((void *)s->labels[LBL_BOT_CLASSIC], 14, 437, 110, 28, 0.76f, 1.316f, C_SOFT);
    ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_BOT_CLASSIC], in_pop ? "< \u8fd4\u56de" : "\u539f\u751f\u83dc\u5355");

    place_panel((void *)s->panels[PNL_BTN_CLOSE], 484, 434, 144, 34);
    style_panel((void *)s->panels[PNL_BTN_CLOSE],
                s->pressed_hit == HIT_BTN_CLOSE ? C_ROW_PRESS : C_BLACK, C_BTN_EDGE, 1.0f);
    place_label_scaled((void *)s->labels[LBL_BOT_CLOSE], 486, 437, 140, 28, 0.78f, 1.282f, C_WHITE);
    ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_BOT_CLOSE], "\u5173\u95ed\u83dc\u5355");

    /* ---- Column 1: Widened Colored Square Sony Category Icon Blocks (x=10..86, y=46..420) ---- */
    for (uint32_t i = 0; i < A7C2_MAX_TABS; i++) {
        int y = 46 + (int)i * 53;
        int is_act = (i == r_sel);
        int is_foc = (is_act && fcol == 0);
        int is_prs = (s->pressed_hit == HIT_TAB_BASE + (int)i);
        if (RAIL_TO_TAB[i] <= tabs) {
            const unsigned char *bg = is_prs ? C_ROW_PRESS : (is_foc ? C_SONY_ORANGE : (is_act ? C_RAIL_BRIGHT[i] : C_RAIL_IDLE[i]));
            place_panel((void *)s->panels[PNL_TAB0 + i], 10, y, 76, 52);
            style_panel((void *)s->panels[PNL_TAB0 + i], bg, is_foc ? C_WHITE : C_TRANSPARENT, is_foc ? 1.0f : 0.0f);
            draw_rail_icon(s, i, y, bg);
        } else {
            place_panel((void *)s->panels[PNL_TAB0 + i], -100, 0, 1, 1);
            for (uint32_t k = 0; k < A7C2_ICON_PRIMS; k++) place_panel((void *)s->panels[PNL_ICON0 + i * A7C2_ICON_PRIMS + k], -100, 0, 1, 1);
        }
    }

    /* ---- Column 2: Colored Numbered Badges [1]..[14] + Real Group Names + Sony Orange Focus ---- */
    for (int r = 0; r < A7C2_PAGE_ROWS; r++) {
        int pidx = s->page_scroll + r;
        int y = 50 + r * 52;
        if (pidx >= 0 && (uint32_t)pidx < pages) {
            int is_act = ((uint32_t)pidx + 1u == page_sel);
            int is_foc = (is_act && fcol == 1);
            int is_prs = (!in_pop && s->pressed_hit == HIT_PAGE_BASE + r);
            const unsigned char *bg = is_prs ? C_ROW_PRESS : (is_foc ? C_SONY_ORANGE : (is_act ? C_ROW_SEL : C_COL2_BG));

            place_panel((void *)s->panels[PNL_PAGE0 + r], 94, y, 196, 48);
            style_panel((void *)s->panels[PNL_PAGE0 + r], bg, C_TRANSPARENT, 0.0f);

            /* Colored numbered square badge [1], [2], [3]... (Photo 2 exact!) */
            place_panel((void *)s->panels[PNL_PBADGE0 + r], 99, y + 10, 24, 28);
            style_panel((void *)s->panels[PNL_PBADGE0 + r], acc, C_TRANSPARENT, 0.0f);

            char *nt = (char *)s->pnum_txt[r];
            uint_append(nt, 0, 4, (uint32_t)pidx + 1u, 0);
            place_label_scaled((void *)s->labels[LBL_PNUM0 + r], 99, y + 10, 24, 28, 0.72f, 1.389f, C_WHITE);
            ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_PNUM0 + r], nt);

            const char *gname = get_real_group_name(tab_sel, (uint32_t)pidx, (char *)s->page_fb[r]);
            place_label_scaled((void *)s->labels[LBL_PAGE0 + r], 128, y + 10, 160, 28,
                               0.75f, 1.333f, is_act ? C_WHITE : (in_pop ? C_DIM : C_SOFT));
            ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_PAGE0 + r], gname);
        } else {
            place_panel((void *)s->panels[PNL_PAGE0 + r], -200, 0, 1, 1);
            place_panel((void *)s->panels[PNL_PBADGE0 + r], -200, 0, 1, 1);
            place_label_scaled((void *)s->labels[LBL_PNUM0 + r], -200, 0, 1, 1, 0.72f, 1.389f, C_DIM);
            place_label_scaled((void *)s->labels[LBL_PAGE0 + r], -200, 0, 1, 1, 0.75f, 1.333f, C_DIM);
        }
    }

    /* Small white scroll-more bar at bottom of Col 2 if more pages below */
    if ((uint32_t)(s->page_scroll + A7C2_PAGE_ROWS) < pages) {
        place_panel((void *)s->panels[PNL_MORE_DOWN], 180, 417, 24, 4);
        style_panel((void *)s->panels[PNL_MORE_DOWN], C_WHITE, C_TRANSPARENT, 0.0f);
    } else {
        place_panel((void *)s->panels[PNL_MORE_DOWN], -50, 0, 1, 1);
    }

    /* 结构转储：每页/每 tab 一次（找「禁用项」标志位用） */
    if (menu && rows && (page_sel != s->dump_last_page || tab_sel != s->dump_last_tab) &&
        s->dump_cnt < 60u) {
        s->dump_cnt++;
        s->dump_last_page = page_sel;
        s->dump_last_tab = tab_sel;
        a7c2_log("Dpage", page_sel);
        a7c2_log("Dtab", tab_sel);
        dump_page_rows(menu, rows);
    }

    /* ---- Column 3: Settings List OR In-Place Option Drawer (Solid Sony Orange Focus!) ---- */
    if (in_pop) {
        uint32_t popup = menu + 0xfb20u;
        int (*popup_get_count)(uint32_t) = (void *)MT_POPUP_GET_COUNT;
        int total_i = popup_get_count(popup);
        unsigned total = (total_i > 0) ? (unsigned)total_i : 0u;
        unsigned vis_cnt = rd8(popup, 0x6480u);
        unsigned top = rd8(popup, 0x648cu);
        unsigned sel = rd8(popup, 0x648du);
        if (vis_cnt > A7C2_SET_ROWS) vis_cnt = A7C2_SET_ROWS;

        for (unsigned r = 0; r < A7C2_SET_ROWS; r++) {
            int y = 52 + (int)r * 60;
            if (r < vis_cnt && top + r < total) {
                int is_act = (r == sel);
                int is_prs = (s->pressed_hit == HIT_ROW_BASE + (int)r);
                const unsigned char *bg = is_prs ? C_ROW_PRESS : (is_act ? C_SONY_ORANGE : C_COL3_BG);
                place_panel((void *)s->panels[PNL_ROW0 + r], 300, y, 330, 54);
                style_panel((void *)s->panels[PNL_ROW0 + r], bg, C_TRANSPARENT, 0.0f);

                place_label_scaled((void *)s->labels[LBL_ROW_NAME0 + r], 312, y + 12, 262, 30,
                                   0.82f, 1.220f, C_WHITE);
                set_label_from_src((void *)s->labels[LBL_ROW_NAME0 + r], (void *)(popup + 0x1070u + r * 0x398u));

                place_label_scaled((void *)s->labels[LBL_ROW_VAL0 + r], 578, y + 12, 44, 30,
                                   0.78f, 1.282f, C_WHITE);
                ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_ROW_VAL0 + r], is_act ? "OK" : "");
            } else {
                place_panel((void *)s->panels[PNL_ROW0 + r], -400, 0, 1, 1);
                place_label_scaled((void *)s->labels[LBL_ROW_NAME0 + r], -400, 0, 1, 1, 0.82f, 1.22f, C_DIM);
                place_label_scaled((void *)s->labels[LBL_ROW_VAL0 + r], -400, 0, 1, 1, 0.78f, 1.28f, C_DIM);
            }
        }
        return;
    }

    for (uint32_t r = 0; r < A7C2_SET_ROWS; r++) {
        int y = 52 + (int)r * 60;
        if (r < rows) {
            int is_act = (r + 1u == row_sel);
            int is_foc = (is_act && fcol == 2);
            int is_prs = (s->pressed_hit == HIT_ROW_BASE + (int)r);
            const unsigned char *bg = is_prs ? C_ROW_PRESS : (is_foc ? C_SONY_ORANGE : (is_act ? C_ROW_SEL : C_COL3_BG));
            uint32_t btn = menu + 0x9350u + r * 0x1118u;

            place_panel((void *)s->panels[PNL_ROW0 + r], 300, y, 330, 54);
            style_panel((void *)s->panels[PNL_ROW0 + r], bg, C_TRANSPARENT, 0.0f);

            place_label_scaled((void *)s->labels[LBL_ROW_NAME0 + r], 310, y + 12, 206, 30,
                               0.78f, 1.282f, C_WHITE);
            set_label_from_src((void *)s->labels[LBL_ROW_NAME0 + r], (void *)(btn + 0x7c8u));

            place_label_scaled((void *)s->labels[LBL_ROW_VAL0 + r], 518, y + 12, 106, 30,
                               0.75f, 1.333f, is_foc ? C_WHITE : C_VAL);
            set_label_from_src((void *)s->labels[LBL_ROW_VAL0 + r], (void *)(btn + 0xb60u));
            {   /* 探针：值对象的 resid 变了就记一行（定位原生何时真正更新） */
                uint32_t vres = ((get_u32_fn)FN_LABEL_GET_RESID)((void *)(btn + 0xb60u));
                if (vres != s->last_vres[r]) {
                    s->last_vres[r] = vres;
                    { static const char VT[6][3] = {"V0","V1","V2","V3","V4","V5"}; a7c2_log(VT[r < 6 ? r : 0], vres); }
                }
            }
        } else {
            place_panel((void *)s->panels[PNL_ROW0 + r], -400, 0, 1, 1);
            place_label_scaled((void *)s->labels[LBL_ROW_NAME0 + r], -400, 0, 1, 1, 0.78f, 1.282f, C_DIM);
            place_label_scaled((void *)s->labels[LBL_ROW_VAL0 + r], -400, 0, 1, 1, 0.75f, 1.333f, C_DIM);
        }
    }
    /* ---- Mods 页：快门音入口行 / 展开后的快门项目列表 ---- */
    if (tab_sel == 7u && rows <= 5u) {
        if (!s->sfx_page) {
            int rr = 5;
            int yy = 52 + rr * 60;
            int is_prs = (s->pressed_hit == HIT_ROW_BASE + rr);
            const char *txt = s->sfx_has_sd ? "\xe5\xbf\xab\xe9\x97\xa8\xe9\x9f\xb3\xc2\xb7SD"
                                            : "\xe5\xbf\xab\xe9\x97\xa8\xe9\x9f\xb3\xc2\xb7\xe5\x86\x85\xe7\xbd\xae";
            place_panel((void *)s->panels[PNL_ROW0 + rr], 300, yy, 330, 54);
            style_panel((void *)s->panels[PNL_ROW0 + rr], is_prs ? C_ROW_PRESS : C_COL3_BG, C_TRANSPARENT, 0.0f);
            place_label_scaled((void *)s->labels[LBL_ROW_NAME0 + rr], 310, yy + 12, 220, 30, 0.78f, 1.282f, C_WHITE);
            ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_ROW_NAME0 + rr], txt);
            place_label_scaled((void *)s->labels[LBL_ROW_VAL0 + rr], 540, yy + 12, 80, 30, 0.75f, 1.333f, C_VAL);
            ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_ROW_VAL0 + rr], s->sfx_muted ? "OFF" : "ON");
        } else {
            static const char *NM[4] = { "\xe5\xbf\xab\xe9\x97\xa8\xe9\x9f\xb3", "\xe9\x9f\xb3\xe6\x95\x88", "\xe9\x9f\xb3\xe9\x87\x8f", "\xe8\xbf\x94\xe5\x9b\x9e" };
            static const char *VV[3] = { "\xe4\xbd\x8e", "\xe4\xb8\xad", "\xe9\xab\x98" };
            for (int i = 0; i < 4; i++) {
                int rr = 2 + i;
                int yy = 52 + rr * 60;
                int is_prs = (s->pressed_hit == HIT_ROW_BASE + rr);
                const char *v = "";
                place_panel((void *)s->panels[PNL_ROW0 + rr], 300, yy, 330, 54);
                style_panel((void *)s->panels[PNL_ROW0 + rr], is_prs ? C_ROW_PRESS : C_ROW_SEL, C_TRANSPARENT, 0.0f);
                place_label_scaled((void *)s->labels[LBL_ROW_NAME0 + rr], 310, yy + 12, 150, 30, 0.78f, 1.282f, C_WHITE);
                ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_ROW_NAME0 + rr], NM[i]);
                if (i == 0) v = s->sfx_muted ? "OFF" : "ON";
                else if (i == 1) v = s->sfx_has_sd ? "SD" : "\xe5\x86\x85\xe7\xbd\xae";
                else if (i == 2) v = VV[s->sfx_vol > 2u ? 2u : s->sfx_vol];
                place_label_scaled((void *)s->labels[LBL_ROW_VAL0 + rr], 470, yy + 12, 150, 30, 0.75f, 1.333f, C_VAL);
                ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_ROW_VAL0 + rr], v);
            }
        }
    }

