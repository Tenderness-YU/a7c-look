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

#define A7C2_MAX_TABS    7
#define A7C2_PAGE_ROWS   7
#define A7C2_SET_ROWS    7
/* 插件页(mods)里「屏幕校色」的行号（1 基）。装的 mod 顺序变化时要改这里。
 * 2026-12-15 确认：插件行按「名称字节序」排序（不是加载序！）。
 * 汉化后 5 行序：1 A7C II 菜单 / 2 屏幕校色 / 3 快门音效 / 4 滤镜 / 5 遮罩选项
 * 任一 mod 改名都会改变行序，改名后必须重算这里。*/
#define A7C2_SC_ROW      2u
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
#define FN_LABEL_GET_TEXT   (LIBOBJ_REF_BASE + 0x00115553u)  /* GEN_Label::getText() */
#define FN_LABEL_SET_HALIGN (LIBOBJ_REF_BASE + 0x001155ddu)
#define FN_LABEL_SET_VALIGN (LIBOBJ_REF_BASE + 0x0011572bu)
#define FN_LABEL_SET_FONT   (LIBOBJ_REF_BASE + 0x0011564fu)
#define FN_LAYER_SET_ACTIVE (LIBOBJ_REF_BASE + 0x00615423u)
#define FN_LAYER_SET_CLEAR  (LIBOBJ_REF_BASE + 0x0061544du)
#define FN_WGT_SET_ANIMATE  (LIBOBJ_REF_BASE + 0x0062cc49u)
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
#define FN_WGT_SET_SELF_DISP (LIBOBJ_REF_BASE + 0x00162087u) /* LayoutableWidgetBase::setSelfDispState(bool) */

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
    LBL_ROW_NAME0 = 18,      /* 18..24 (7 setting/option names) */
    LBL_ROW_VAL0 = 25,       /* 25..31 (7 setting values / active mark) */
    A7C2_NUM_LABELS = 32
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

    /* ---- 快门音面板状态（新增，放尾部：不影响原有字段偏移）---- */
    uint32_t vpg;           /* 插件页当前页：1=插件 2=快门音 3=对焦包围 */
    uint32_t ui_sel;        /* 页2/3 里当前选中的行（按键用） */
    uint32_t mv_at_ms;      /* 触摸确认后补刷的时间点（静音拍摄显示滞后）*/
    uint32_t mv_row;        /* 要补刷的行号 */
    uint32_t sfx_muted;     /* 缓存：/tmp/jiritsu/sfx_off 存在 */
    uint32_t sfx_has_sd;    /* 缓存：sfx_cur 非空 */
    uint32_t sfx_vol;       /* 缓存：0/1/2 */
    uint32_t sfx_dirty;     /* 需要重读缓存 */
    uint32_t trace_cnt;     /* 逐帧埋点计数（调试用） */
    uint32_t trace_ev;      /* 事件埋点计数（按键/补刷，不跟逐帧抢额度）*/
    uint32_t got_last;      /* GOT 去重 */
    uint32_t guard_until;   /* 切页签后的防闪窗口 */
    char     sfx_name[28];  /* 当前选中的 SD 音效名 */
    char     sfx_txt[40];   /* 折叠行显示文本（快门音·xxx） */
    char     ui_title[40];  /* 面包屑标题 */
    uint32_t bkt_n;         /* 对焦包围：张数 */
    uint32_t bkt_step;      /* 对焦包围：步进档 1..7 */
    uint32_t bkt_wait;      /* 对焦包围：间隔 ms */
    uint32_t bkt_delay;     /* 对焦包围：倒计时 ms */
    /* ---- 对焦包围执行器状态（必须在 bss 里跑：mod 不允许 .data）---- */
    uint32_t bk_run;        /* 1 = 执行中 */
    uint32_t bk_ph;         /* 0..3 相位 */
    uint32_t bk_n;          /* 已拍张数 */
    uint32_t bk_due;        /* 下一步时间点 */
    uint32_t hb_sec;        /* 埋点：上一次心跳的秒数 */
    uint32_t sc_row;        /* 插件页里「屏幕校色」的行号（1 基，运行时按行名文本识别；0=没找到） */

    /* ---- 回放遮罩辅助框 overlay ---- */
    void    *pb_layer;
    uint32_t pb_layer_id;
    uint32_t pb_ov_on;
    uint32_t pb_ov_hash;
    uint32_t pb_grid_addr;   /* 原生三分线控件地址（ACT_IconGridLine 实例） */
    uint32_t pb_grid_hidden; /* 1 = 当前被我们隐藏 */
    uint8_t  pb_panels[12][A7C2_PANEL_BYTES];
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
    __asm__ volatile("svc 0" : "+r"(r0), "+r"(r1), "+r"(r2), "+r"(r7) : : "memory", "cc", "r3");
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

/* ---- 崩溃埋点：写 /tmp/jiritsu/trace.log（vfat，重启不丢）---- */
#if A7C2_TRACE
static void a7c2_trace_raw(const char *s, unsigned v)
{
    char b[40];
    int i = 0, k;
    static const char hx[] = "0123456789abcdef";
    long fd = sc3(5, (long)"/tmp/jiritsu/trace.log", 0x441, 0644);
    if (fd < 0) return;
    while (s[i] && i < 20) { b[i] = s[i]; i++; }
    b[i++] = ' '; b[i++] = '0'; b[i++] = 'x';
    for (k = 7; k >= 0; k--) b[i++] = hx[(v >> (k * 4)) & 0xFu];
    b[i++] = '\n';
    sc3(4, fd, (long)b, (long)i);
    sc3(6, fd, 0, 0);
}
#endif

static void a7c2_trace(volatile struct a7c2_state *s, const char *tag, unsigned v)
{
#if A7C2_TRACE
    if (!s || s->trace_cnt >= 4000u) return;
    s->trace_cnt++;
    a7c2_trace_raw(tag, v);
#else
    (void)s; (void)tag; (void)v;
#endif
}

/* ---- 快门音控制：纯文件接口，绝不碰原生菜单结构 ---- */
#define SFX_OFF_F   "/tmp/jiritsu/sfx_off"
#define SFX_CUR_F   "/tmp/jiritsu/sfx_cur"
#define SFX_CFG_F   "/tmp/jiritsu/sfx_cfg"
#define SFX_LIST_F  "/tmp/jiritsu/sfx_list.txt"
#define SFX_WR      577
#define SFX_MODE    0644

static int sfx_file_exists(const char *p)
{
    long fd = sc3(5, (long)p, 0, 0);
    if (fd < 0) return 0;
    sc3(6, fd, 0, 0);
    return 1;
}

static int sfx_read_cur(char *out, int cap)
{
    long fd, n;
    int i = 0;
    if (!out || cap < 2) return 0;
    out[0] = '\0';
    fd = sc3(5, (long)SFX_CUR_F, 0, 0);
    if (fd < 0) return 0;
    n = sc3(3, fd, (long)out, (long)((cap - 1 < 27) ? (cap - 1) : 27));
    sc3(6, fd, 0, 0);
    if (n <= 0) { out[0] = '\0'; return 0; }
    while (i < (int)n && out[i] != '\n' && out[i] != '\r') i++;
    out[i] = '\0';
    return i;
}

static void sfx_write_cur(const char *nm)
{
    long fd;
    int n = 0;
    fd = sc3(5, (long)SFX_CUR_F, SFX_WR, SFX_MODE);
    if (fd < 0) return;
    while (nm && nm[n] && n < 27) n++;
    if (n > 0) sc3(4, fd, (long)nm, (long)n);
    sc3(6, fd, 0, 0);
}

static int sfx_get_vol(void)
{
    unsigned char cfg[7];
    long fd, n;
    fd = sc3(5, (long)SFX_CFG_F, 0, 0);
    if (fd < 0) return 2;
    n = sc3(3, fd, (long)cfg, 7);
    sc3(6, fd, 0, 0);
    if (n <= 1) return 2;
    return (cfg[1] > 2u) ? 2 : (int)cfg[1];
}

static void sfx_set_vol(int lv)
{
    unsigned char cfg[7] = {1u, 2u, 0u, 0u, 0u, 0u, 0u};
    long fd;
    fd = sc3(5, (long)SFX_CFG_F, 0, 0);
    if (fd >= 0) { sc3(3, fd, (long)cfg, 7); sc3(6, fd, 0, 0); }
    cfg[0] = 1u;
    cfg[1] = (unsigned char)(lv & 3);
    fd = sc3(5, (long)SFX_CFG_F, SFX_WR, SFX_MODE);
    if (fd < 0) return;
    sc3(4, fd, (long)cfg, 7);
    sc3(6, fd, 0, 0);
}

/* 防闪守卫开关：/tmp/jiritsu/guard 存在=开（默认逻辑），不存在=关（做对照实验用）*/
static uint32_t guard_mode(void)
{
    long fd = sc3(5, (long)"/tmp/jiritsu/guard", 0, 0);
    if (fd < 0) return 0u;
    sc3(6, fd, 0, 0);
    return 1u;
}

/* 静音拍摄显示滞后：补刷策略开关 /tmp/jiritsu/mref（1=行选择抖动 2=补投 ENTER_REL）*/
static uint32_t mref_mode(void)
{
    unsigned char b = 0;
    long fd = sc3(5, (long)"/tmp/jiritsu/mref", 0, 0);
    if (fd < 0) return 0u;
    if (sc3(3, fd, (long)&b, 1) != 1) b = 0;
    sc3(6, fd, 0, 0);
    return (b >= '0' && b <= '9') ? (uint32_t)(b - '0') : 0u;
}

/* 让 payload 立刻重载音效：摸一下 sfx_reload（payload 每 tick 检查并无条件清除） */
static void sfx_reload_now(void)
{
    long fd = sc3(5, (long)"/tmp/jiritsu/sfx_reload", SFX_WR, SFX_MODE);
    if (fd >= 0) sc3(6, fd, 0, 0);
}

static void sfx_toggle(void)
{
    if (sfx_file_exists(SFX_OFF_F)) {
        sc3(10, (long)SFX_OFF_F, 0, 0);
    } else {
        long fd = sc3(5, (long)SFX_OFF_F, SFX_WR, SFX_MODE);
        if (fd >= 0) sc3(6, fd, 0, 0);
    }
}

static int sfx_line(const char *flat, int n, int idx, int *len)
{
    int k = 0, c = 0;
    while (k < n) {
        int s0 = k, e;
        while (k < n && flat[k] != '\n' && flat[k] != '\r') k++;
        e = k;
        while (k < n && (flat[k] == '\n' || flat[k] == '\r')) k++;
        if (e <= s0) continue;
        if ((e - s0) == 1 && flat[s0] == '0') continue;
        if (c == idx) { *len = e - s0; return s0; }
        c++;
    }
    *len = 0;
    return -1;
}

static int sfx_line_cnt(const char *flat, int n)
{
    int k = 0, c = 0;
    while (k < n) {
        int s0 = k, e;
        while (k < n && flat[k] != '\n' && flat[k] != '\r') k++;
        e = k;
        while (k < n && (flat[k] == '\n' || flat[k] == '\r')) k++;
        if (e <= s0) continue;
        if ((e - s0) == 1 && flat[s0] == '0') continue;
        c++;
    }
    return c;
}

static void sfx_cycle(void)
{
    char cur[32];
    char flat[280];
    int n, cnt, idx, len, pos, k, cur_len;
    long fd;
    cur[0] = '\0';
    cur_len = sfx_read_cur(cur, (int)sizeof(cur));
    fd = sc3(5, (long)SFX_LIST_F, 0, 0);
    if (fd < 0) { sfx_write_cur(""); return; }
    n = (int)sc3(3, fd, (long)flat, (long)(sizeof(flat) - 1));
    sc3(6, fd, 0, 0);
    if (n <= 0) { sfx_write_cur(""); return; }
    if (n > (int)sizeof(flat) - 1) n = (int)sizeof(flat) - 1;
    flat[n] = '\0';
    cnt = sfx_line_cnt(flat, n);
    if (cnt <= 0) { sfx_write_cur(""); return; }
    idx = -1;
    for (k = 0; k < cnt; k++) {
        pos = sfx_line(flat, n, k, &len);
        if (pos < 0 || len <= 0) continue;
        if (cur_len > 0 && len == cur_len) {
            int same = 1, j;
            for (j = 0; j < len; j++) {
                if (flat[pos + j] != cur[j]) { same = 0; break; }
            }
            if (same) { idx = k; break; }
        }
    }
    if (idx < 0) pos = sfx_line(flat, n, 0, &len);
    else pos = sfx_line(flat, n, idx + 1, &len);
    if (pos < 0 || len <= 0 || len > 27) { sfx_write_cur(""); return; }
    {
        char nm[28];
        for (k = 0; k < len; k++) nm[k] = flat[pos + k];
        nm[len] = '\0';
        sfx_write_cur(nm);
    }
}

static void sfx_refresh(volatile struct a7c2_state *s)
{
    int i = 0, k = 0;
    static const char pre[] = "\xe5\xbf\xab\xe9\x97\xa8\xe9\x9f\xb3\xc2\xb7"; /* 快门音· */
    static const char bi[]  = "\xe5\x86\x85\xe7\xbd\xae";                          /* 内置 */
    s->sfx_muted = (uint32_t)sfx_file_exists(SFX_OFF_F);
    s->sfx_name[0] = '\0';
    s->sfx_has_sd = (sfx_read_cur((char *)s->sfx_name, (int)sizeof(s->sfx_name)) > 0) ? 1u : 0u;
    s->sfx_vol = (uint32_t)sfx_get_vol();
    while (pre[i] && i < 12) { s->sfx_txt[i] = pre[i]; i++; }
    if (s->sfx_has_sd) {
        while (s->sfx_name[k] && i < 39) { s->sfx_txt[i++] = s->sfx_name[k++]; }
    } else {
        k = 0;
        while (bi[k] && i < 39) { s->sfx_txt[i++] = bi[k++]; }
    }
    s->sfx_txt[i] = '\0';
    s->sfx_dirty = 0u;
}

static void a7c2_trace_ev(volatile struct a7c2_state *s, const char *tag, unsigned v)
{
#if A7C2_TRACE
    if (!s || s->trace_ev >= 3000u) return;
    s->trace_ev++;
    a7c2_trace_raw(tag, v);
#else
    (void)s; (void)tag; (void)v;
#endif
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

/* ================= 回放遮罩辅助框：拍摄记录 + 回放叠加 ================= */
#define PB_DB_MAX 64
#define PB_SEEN_MAX 32
#define PB_MAP_PATH "/tmp/jiritsu/mask_map.txt"
#define PB_LOG_PATH "/tmp_bt/mods/pb5.log"
#define PB_CROP_LOG "/tmp_bt/mods/aspect_crop.log"

struct pb_rec {
    char     nm[13];
    uint32_t ratio;
    uint32_t guide;
    uint32_t style;
};
static volatile struct pb_rec pb_db[PB_DB_MAX] __attribute__((section(".data.pb")));
static volatile uint32_t pb_db_n __attribute__((section(".data.pb"))) = 0;
/* 删除原图时联动删除 CROP/ 同名裁剪图（通过 libInfraFsys.so 的 Fsys_* 接口） */
#define PB_FSYS_STAT_SIG0   0x41f0e92du
#define PB_FSYS_STAT_SIG1   0x4971460eu
#define PB_FSYS_REMOVE_SIG0 0xf5adb5f0u
#define PB_FSYS_REMOVE_SIG1 0x49736d8au
#define PB_FSYS_STAT_OFF    0x1b005u
#define PB_FSYS_REMOVE_OFF  0x1a1ddu
#define PB_DQ_MAX 16
typedef int (*pb_fsys_stat_t)(const char *path, void *buf);
typedef int (*pb_fsys_remove_t)(const char *path);
static volatile char pb_dq_nm[PB_DQ_MAX][13] __attribute__((section(".data.pb")));
static volatile uint32_t pb_dq_due[PB_DQ_MAX] __attribute__((section(".data.pb")));
static volatile uint32_t pb_dq_retry[PB_DQ_MAX] __attribute__((section(".data.pb")));
static volatile uint32_t pb_dq_n __attribute__((section(".data.pb"))) = 0;
static volatile char pb_obs_nm[13] __attribute__((section(".data.pb")));
static volatile uint32_t pb_obs_active __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_fsys_base __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_fsys_tried __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_del_next_ms __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_orig_ok __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_orig_folder __attribute__((section(".data.pb"))) = 100u;
static volatile uint32_t pb_drive_ch __attribute__((section(".data.pb"))) = 'B';
static volatile uint32_t pb_orig_probe_ms __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_probe_di __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_probe_off __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_rec_ms __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_rec_i __attribute__((section(".data.pb"))) = 0;
static char pb_path_orig[48] __attribute__((section(".data.pb")));
static char pb_path_crop[32] __attribute__((section(".data.pb")));
static volatile uint32_t pb_obs_since __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_obs_enq_ms __attribute__((section(".data.pb"))) = 0;
static volatile unsigned char pb_stat_buf[256] __attribute__((section(".data.pb")));
static uint32_t pb_find_fsys(void);
static void pb_del_work(uint32_t now);
static void pb_reconcile(uint32_t now, pb_fsys_stat_t fstat);

static volatile char pb_seen[PB_SEEN_MAX][13] __attribute__((section(".data.pb")));
static volatile uint32_t pb_seen_n __attribute__((section(".data.pb"))) = 0;
static volatile char pb_io[2048] __attribute__((section(".data.pb")));
static volatile uint32_t pb_db_loaded __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_cap_ms __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_crop_log_last __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_name_scan_until __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_last_name_hash __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_cfg_toggle __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_cfg_ratio __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_cfg_guide __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_cfg_style __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_cfg_area __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_cfg_valid __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_ac_base __attribute__((section(".data.pb")));
static volatile uint32_t pb_ac_scan_ms __attribute__((section(".data.pb")));
static uint32_t pb_find_ac(void);
static void pb_overlay_tick(volatile struct a7c2_state *s, uint32_t now);

static int pb_name_ok_any(const volatile char *p) {
    /* 相机文件名前缀可改（DSC / LDY / 自定义 3 字母），只按 8.3 结构判断：AAA#####.JPG/ARW */
    if (p[0] < 'A' || p[0] > 'Z' || p[1] < 'A' || p[1] > 'Z' || p[2] < 'A' || p[2] > 'Z') return 0;
    if (p[8] != '.') return 0;
    for (int k = 3; k <= 7; k++) if (p[k] < '0' || p[k] > '9') return 0;
    return (p[9] == 'J' && p[10] == 'P' && p[11] == 'G') ||
           (p[9] == 'A' && p[10] == 'R' && p[11] == 'W');
}
static int pb_name_ok(const volatile char *p) {
    return pb_name_ok_any(p) && p[9] == 'J';
}
static int pb_stem_eq(const volatile char *a, const char *b) {
    for (int k = 0; k < 8; k++) if (a[k] != b[k]) return 0;
    return 1;
}
static void pb_to_jpg(char out[13], const volatile char *in) {
    for (int k = 0; k < 12; k++) out[k] = in[k];
    out[9] = 'J'; out[10] = 'P'; out[11] = 'G'; out[12] = 0;
}
static int pb_name_eq(const volatile char *a, const char *b) {
    for (int k = 0; k < 12; k++) if (a[k] != b[k]) return 0;
    return 1;
}
static void pb_log_raw(const char *buf, int n) {
#ifdef A7C2_PROBE
    if (n <= 0) return;
    long fd = sc3(5, (long)PB_LOG_PATH, 0x441, 0644);
    if (fd >= 0) { sc3(4, fd, (long)buf, (long)n); sc3(6, fd, 0, 0); }
#endif
}

static void pb_log_name(char tag, uint32_t now, const char *nm, uint32_t r, uint32_t g, uint32_t st, uint32_t extra) {
    char buf[112]; int i = 0;
    const char hx[] = "0123456789abcdef";
    buf[i++] = tag; buf[i++] = ' ';
    for (int j = 7; j >= 0; j--) buf[i++] = hx[(now >> (j * 4)) & 0xFu];
    buf[i++] = ' ';
    for (int k = 0; k < 12; k++) buf[i++] = nm[k];
    buf[i++] = ' ';
    for (int j = 7; j >= 0; j--) buf[i++] = hx[(extra >> (j * 4)) & 0xFu];
    buf[i++] = ' '; buf[i++] = (char)('0' + (r & 0xFu));
    buf[i++] = ' '; buf[i++] = (char)('0' + (g & 0xFu));
    buf[i++] = ' '; buf[i++] = (char)('0' + (st & 0xFu));
    buf[i++] = '\n';
    pb_log_raw(buf, i);
}
static int pb_db_find(const char *nm) {
    uint32_t n = pb_db_n;
    if (n > PB_DB_MAX) n = PB_DB_MAX;
    for (uint32_t i = 0; i < n; i++) {
        if (pb_stem_eq(pb_db[i].nm, nm)) return (int)i;
    }
    return -1;
}
static int pb_seen_find(const char *nm) {
    uint32_t n = pb_seen_n;
    if (n > PB_SEEN_MAX) n = PB_SEEN_MAX;
    for (uint32_t i = 0; i < n; i++) {
        if (pb_name_eq(pb_seen[i], nm)) return 1;
    }
    return 0;
}
static void pb_seen_add(const char *nm) {
    if (pb_seen_n >= PB_SEEN_MAX) return;
    for (int k = 0; k < 12; k++) pb_seen[pb_seen_n][k] = nm[k];
    pb_seen[pb_seen_n][12] = 0;
    pb_seen_n++;
}
static void pb_append_map_file(const char *nm, uint32_t r, uint32_t g, uint32_t st) {
    char line[24]; int i = 0;
    for (int k = 0; k < 12; k++) line[i++] = nm[k];
    line[i++] = ' '; line[i++] = (char)('0' + (r & 0xFu));
    line[i++] = ' '; line[i++] = (char)('0' + (g & 0xFu));
    line[i++] = ' '; line[i++] = (char)('0' + (st & 0xFu));
    line[i++] = '\n';
    long fd = sc3(5, (long)PB_MAP_PATH, 0x241, 0644);
    if (fd < 0) fd = sc3(5, (long)PB_MAP_PATH, 0x441, 0644);
    if (fd >= 0) {
        sc3(4, fd, (long)line, (long)i);
        sc3(6, fd, 0, 0);
    }
}
static void pb_db_add(const char *nm, uint32_t r, uint32_t g, uint32_t st, int persist) {
#ifdef A7C2_PROBE
    uint32_t now = now_ms();
#else
    uint32_t now = 0;
#endif
    if (pb_db_find(nm) >= 0) return;
    if (pb_db_n >= PB_DB_MAX) return;
    uint32_t idx = pb_db_n;
    for (int k = 0; k < 12; k++) pb_db[idx].nm[k] = nm[k];
    pb_db[idx].nm[12] = 0;
    pb_db[idx].ratio = r;
    pb_db[idx].guide = g;
    pb_db[idx].style = st;
    pb_db_n = idx + 1u;
    if (persist) {
        pb_append_map_file(nm, r, g, st);
        pb_log_name('N', now, nm, r, g, st, 0u);
    }
}
static void pb_load_db(void) {
    if (pb_db_loaded) return;
    pb_db_loaded = 1u;
    pb_db_n = 0;
    pb_seen_n = 0;
    long fd = sc3(5, (long)PB_MAP_PATH, 0, 0);
    if (fd < 0) return;
    long n = sc3(3, fd, (long)pb_io, 2047);
    sc3(6, fd, 0, 0);
    if (n <= 0) return;
    pb_io[n] = 0;
    int i = 0;
    while (i + 18 < n) {
        char c = pb_io[i];
        if (c == 'D' && pb_name_ok((const volatile char *)&pb_io[i]) &&
            pb_io[i + 12] == ' ' && pb_io[i + 13] >= '0' && pb_io[i + 13] <= '9' &&
            pb_io[i + 14] == ' ' && pb_io[i + 15] >= '0' && pb_io[i + 15] <= '9' &&
            pb_io[i + 16] == ' ' && pb_io[i + 17] >= '0' && pb_io[i + 17] <= '9') {
            char nm[13];
            for (int k = 0; k < 12; k++) nm[k] = pb_io[i + k];
            nm[12] = 0;
            uint32_t r = (uint32_t)(pb_io[i + 13] - '0');
            uint32_t g = (uint32_t)(pb_io[i + 15] - '0');
            uint32_t st = (uint32_t)(pb_io[i + 17] - '0');
            pb_db_add(nm, r, g, st, 0);
            if (!pb_seen_find(nm)) pb_seen_add(nm);
            i += 19;
        } else {
            i++;
        }
    }
}
static long pb_file_size(const char *path) {
    long fd = sc3(5, (long)path, 0, 0);
    if (fd < 0) return -1;
    long sz = sc3(19, fd, 0, 2);
    sc3(6, fd, 0, 0);
    return sz;
}
static void pb_scan_ac_names(uint32_t now, int record) {
    if (!pb_ac_base) return;
    uint32_t base = pb_ac_base + 0x5d80u;
    const volatile char *p = (const volatile char *)(uintptr_t)base;
    for (uint32_t i = 0; i + 12u < 0x3000u; i++) {
        if (!pb_name_ok(p + i)) continue;
        char nm[13];
        for (int k = 0; k < 12; k++) nm[k] = p[i + k];
        nm[12] = 0;
        if (!pb_seen_find(nm)) {
            pb_seen_add(nm);
            if (record && pb_db_find(nm) < 0) {
                uint32_t r = pb_cfg_ratio & 0xFu;
                uint32_t g = pb_cfg_guide & 0xFu;
                uint32_t st = pb_cfg_style & 0xFu;
                if (r > 8u) r = 0u;
                if (g > 2u) g = 1u;
                if (st > 3u) st = 0u;
                pb_db_add(nm, r, g, st, 1);
            }
        }
        i += 11u;
    }
}
static void pb_capture_tick(uint32_t now) {
    pb_load_db();
    if (!pb_ac_base) {
        if ((uint32_t)(now - pb_ac_scan_ms) < 1500u) return;
        pb_ac_scan_ms = now;
        uint32_t b = pb_find_ac();
        if (!b) return;
        pb_ac_base = b;
        pb_cfg_valid = 0u;
        pb_crop_log_last = 0xFFFFFFFFu;
        pb_seen_n = 0u;
        /* baseline: ignore filenames already present before any new capture */
        pb_scan_ac_names(now, 0);
        for (uint32_t i = 0; i < pb_db_n; i++) {
            char nm[13];
            for (int k = 0; k < 12; k++) nm[k] = pb_db[i].nm[k];
            nm[12] = 0;
            if (!pb_seen_find(nm)) pb_seen_add(nm);
        }
    }
    if ((uint32_t)(now - pb_cap_ms) < 250u) return;
    pb_cap_ms = now;
    uint32_t ab = pb_ac_base + 0x5d80u;
    uint32_t v_toggle = rd32(ab, 0x24u);
    uint32_t v_ratio  = rd32(ab, 0x28u);
    uint32_t v_style  = rd32(ab, 0x30u);
    uint32_t v_guide  = rd32(ab, 0x34u);
    uint32_t v_area   = rd32(ab, 0x38u);
    int valid = (v_toggle <= 1u && v_ratio <= 8u && v_style <= 3u && v_guide <= 2u && v_area <= 1u);
    if (valid) {
        if (!pb_cfg_valid || v_toggle != pb_cfg_toggle || v_ratio != pb_cfg_ratio ||
            v_style != pb_cfg_style || v_guide != pb_cfg_guide || v_area != pb_cfg_area) {
            pb_cfg_toggle = v_toggle; pb_cfg_ratio = v_ratio;
            pb_cfg_style = v_style; pb_cfg_guide = v_guide; pb_cfg_area = v_area;
            pb_cfg_valid = 1u;
        }
    }
    long sz = pb_file_size(PB_CROP_LOG);
    if (sz >= 0) {
        if (pb_crop_log_last == 0xFFFFFFFFu) {
            pb_crop_log_last = (uint32_t)sz;
        } else if ((uint32_t)sz != pb_crop_log_last) {
            pb_crop_log_last = (uint32_t)sz;
            pb_name_scan_until = now + 3000u;
        }
    }
    if (pb_name_scan_until && (int32_t)(now - pb_name_scan_until) < 0) {
        pb_scan_ac_names(now, pb_cfg_valid && pb_cfg_toggle != 0u);
    } else if (pb_name_scan_until) {
        pb_name_scan_until = 0u;
    }
}

#ifdef A7C2_PROBE
/* 回放探测探针 v2：日志写 /tmp/jiritsu/pb3.log（相机内置 vfat，拔 USB 后仍在） */
#define PB2_FN_GET_PB      (0x162a0000u + 0x004a47e1u)
#define PB2_FN_GET_USB     (0x162a0000u + 0x005b6c41u)
#define PB2_FN_GET_MENU    (0x162a0000u + 0x004a4025u)
#define PB2_FN_GET_SPECIAL (0x162a0000u + 0x004a67ddu)

static volatile uint32_t pb_lines __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_init_done __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_has13055 __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_snap_ms __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_last_gate __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_last_pb __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_last_usb __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_last_sec __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb2_pending __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb2_last_scan __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_ac_base __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_ac_scan_ms __attribute__((section(".data.pb"))) = 0;
static volatile uint32_t pb_ac_last0 __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_ac_last1 __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_ac_last2 __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_ac_last3 __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_ac_last4 __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_ac_last5 __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_p0h __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_p1h __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_p2h __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_p3h __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_p4h __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile uint32_t pb_p5h __attribute__((section(".data.pb"))) = 0xFFFFFFFFu;
static volatile char pb_map_line[192] __attribute__((section(".data.pb")));
static volatile char pb_map_buf[512] __attribute__((section(".data.pb")));
static void pb_putc(char *b, int *i, char c) { if (*i < 110) b[(*i)++] = c; }
static void pb_hex32(char *b, int *i, uint32_t v) {
    const char h[] = "0123456789abcdef";
    for (int k = 7; k >= 0; k--) pb_putc(b, i, h[(v >> (k * 4)) & 0xFu]);
}
static void pb_line(char tag, uint32_t a, uint32_t b, uint32_t c, uint32_t d,
                    uint32_t e, uint32_t f, uint32_t g, uint32_t h2) {
    char buf[112]; int i = 0;
    if (pb_lines >= 6000u) return;
    pb_lines++;
    pb_putc(buf, &i, tag);
    uint32_t vs[8] = { a, b, c, d, e, f, g, h2 };
    for (int k = 0; k < 8; k++) { pb_putc(buf, &i, ' '); pb_hex32(buf, &i, vs[k]); }
    pb_putc(buf, &i, '\n');
    long fd = sc3(5, (long)"/tmp/jiritsu/pb5.log", 0x441, 0644);
    if (fd >= 0) { sc3(4, fd, (long)buf, (long)i); sc3(6, fd, 0, 0); }
}
static void pb_sline(uint32_t now, uint32_t addr, const char *nm) {
    char buf[64]; int i = 0;
    if (pb_lines >= 6000u) return;
    pb_lines++;
    pb_putc(buf, &i, 'S'); pb_putc(buf, &i, ' ');
    pb_hex32(buf, &i, now); pb_putc(buf, &i, ' ');
    pb_hex32(buf, &i, addr); pb_putc(buf, &i, ' ');
    for (int k = 0; k < 12 && nm[k]; k++) pb_putc(buf, &i, nm[k]);
    pb_putc(buf, &i, '\n');
    long fd = sc3(5, (long)"/tmp/jiritsu/pb5.log", 0x441, 0644);
    if (fd >= 0) { sc3(4, fd, (long)buf, (long)i); sc3(6, fd, 0, 0); }
}
static int pb_contains(const char *line, int n, const char *needle) {
    int m = 0; while (needle[m]) m++;
    for (int i = 0; i + m <= n; i++) {
        int j = 0; while (j < m && line[i + j] == needle[j]) j++;
        if (j == m) return 1;
    }
    return 0;
}
static void pb2_scan_region(uint32_t lo, uint32_t hi, uint32_t now, uint32_t *cnt, uint32_t *bytes) {
    if (hi <= lo || hi - lo > 8u * 1024u * 1024u) return;
    *bytes += hi - lo;
    for (uint32_t a = lo; a + 12u <= hi; a++) {
        const volatile uint8_t *p = (const volatile uint8_t *)(uintptr_t)a;
        if (p[0] != 'D' || p[1] != 'S' || p[2] != 'C') continue;
        if (p[3] < '0' || p[3] > '9' || p[4] < '0' || p[4] > '9' ||
            p[5] < '0' || p[5] > '9' || p[6] < '0' || p[6] > '9' ||
            p[7] < '0' || p[7] > '9' || p[8] != '.') continue;
        if (!((p[9] == 'J' && p[10] == 'P' && p[11] == 'G') ||
              (p[9] == 'A' && p[10] == 'R' && p[11] == 'W'))) continue;
        char nm[13]; nm[12] = 0;
        for (int k = 0; k < 12; k++) nm[k] = (char)p[k];
        (*cnt)++;
        if (*cnt <= 64u) pb_sline(now, a, nm);
        a += 11u;
    }
}
static void pb2_scan(void) {
    uint32_t now = now_ms();
    uint32_t cnt = 0, bytes = 0;
    char line[192];
    int ll = 0;
    long fd = sc3(5, (long)"/proc/self/maps", 0, 0);
    if (fd < 0) return;
    char rb[512];
    long n = 0;
    while ((n = sc3(3, fd, (long)rb, 512)) > 0) {
        for (long k = 0; k < n; k++) {
            char c = rb[k];
            if (c == '\n') {
                line[ll] = 0;
                if (ll > 10) {
                    uint32_t lo = 0, hi = 0; int i = 0;
                    while (i < ll && line[i] != '-') {
                        char ch = line[i]; int v = -1;
                        if (ch >= '0' && ch <= '9') v = ch - '0';
                        else if (ch >= 'a' && ch <= 'f') v = ch - 'a' + 10;
                        if (v < 0) break; lo = (lo << 4) | (uint32_t)v; i++;
                    }
                    if (i < ll && line[i] == '-') {
                        i++;
                        while (i < ll && line[i] != ' ') {
                            char ch = line[i]; int v = -1;
                            if (ch >= '0' && ch <= '9') v = ch - '0';
                            else if (ch >= 'a' && ch <= 'f') v = ch - 'a' + 10;
                            if (v < 0) break; hi = (hi << 4) | (uint32_t)v; i++;
                        }
                    }
                    if (hi > lo && i + 4 < ll) {
                        while (i < ll && line[i] == ' ') i++;
                        int rw = (line[i] == 'r' && line[i + 1] == 'w' && line[i + 3] == 'p');
                        if (rw) {
                            int want = pb_contains(line, ll, "libObj.so") ||
                                       pb_contains(line, ll, "viewUnified2.so") ||
                                       pb_contains(line, ll, "viewUnified6.so") ||
                                       pb_contains(line, ll, "[heap]") ||
                                       pb_contains(line, ll, "[stack]") ||
                                       (lo >= 0x1c9c1000u && hi <= 0x1ce15000u) ||
                                       (lo >= 0x1c200000u && hi <= 0x1c300000u);
                            if (want) pb2_scan_region(lo, hi, now, &cnt, &bytes);
                        }
                    }
                }
                ll = 0;
            } else if (ll < 190) {
                line[ll++] = c;
            }
        }
    }
    sc3(6, fd, 0, 0);
    pb_line('E', now, cnt, bytes, 0, 0, 0, 0, 0);
}
static int pb2_pb(void) { return ((int (*)(void))PB2_FN_GET_PB)(); }
static int pb2_usb(void) { return ((int (*)(void))PB2_FN_GET_USB)(); }
static int pb2_menu(void) { return ((int (*)(void))PB2_FN_GET_MENU)(); }
static int pb2_special(void) { return ((int (*)(void))PB2_FN_GET_SPECIAL)(); }

static void pb_nline(uint32_t now, uint32_t addr, const char *nm) {
    char buf[72]; int i = 0;
    if (pb_lines >= 6000u) return;
    pb_lines++;
    pb_putc(buf, &i, 'P'); pb_putc(buf, &i, ' ');
    pb_hex32(buf, &i, now); pb_putc(buf, &i, ' ');
    pb_hex32(buf, &i, addr); pb_putc(buf, &i, ' ');
    for (int k = 0; k < 12 && nm[k]; k++) pb_putc(buf, &i, nm[k]);
    pb_putc(buf, &i, '\n');
    long fd = sc3(5, (long)"/tmp/jiritsu/pb5.log", 0x441, 0644);
    if (fd >= 0) { sc3(4, fd, (long)buf, (long)i); sc3(6, fd, 0, 0); }
}
static uint32_t pb_name_hash(const char *nm) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < 12; i++) { h ^= (uint8_t)nm[i]; h *= 16777619u; }
    return h;
}
static void pb_check_names(uint32_t now) {
    const uint32_t addrs[6] = { 0x00167abau, 0x00167bcbu, 0x00271ed3u,
                                0x0027c38fu, 0x001715b6u, 0x001c26cb74u };
    volatile uint32_t *hs[6] = { &pb_p0h, &pb_p1h, &pb_p2h, &pb_p3h, &pb_p4h, &pb_p5h };
    for (int n = 0; n < 6; n++) {
        const volatile char *p = (const volatile char *)(uintptr_t)addrs[n];
        if (p[0] != 'D' || p[1] != 'S' || p[2] != 'C') continue;
        if (p[3] < '0' || p[3] > '9' || p[4] < '0' || p[4] > '9' ||
            p[5] < '0' || p[5] > '9' || p[6] < '0' || p[6] > '9' ||
            p[7] < '0' || p[7] > '9' || p[8] != '.') continue;
        if (!((p[9] == 'J' && p[10] == 'P' && p[11] == 'G') ||
              (p[9] == 'A' && p[10] == 'R' && p[11] == 'W'))) continue;
        char nm[12];
        for (int k = 0; k < 12; k++) nm[k] = p[k];
        uint32_t h = pb_name_hash(nm);
        if (h != *hs[n]) {
            *hs[n] = h;
            pb_nline(now, addrs[n], nm);
        }
    }
}
static int pb_mem_eq18(const volatile char *p, const char *s) {
    for (int i = 0; i < 18; i++) if (p[i] != s[i]) return 0;
    return 1;
}
static uint32_t pb_find_ac(void) {
    char *line = (char *)pb_map_line;
    int ll = 0;
    long fd = sc3(5, (long)"/proc/self/maps", 0, 0);
    if (fd < 0) return 0u;
    char *rb = (char *)pb_map_buf;
    long n = 0;
    uint32_t found = 0u;
    while ((n = sc3(3, fd, (long)rb, 512)) > 0 && !found) {
        for (long k = 0; k < n; k++) {
            char c = rb[k];
            if (c == '\n') {
                line[ll] = 0;
                if (ll > 12) {
                    uint32_t lo = 0, hi = 0; int i = 0;
                    while (i < ll && line[i] != '-') {
                        char ch = line[i]; int v = -1;
                        if (ch >= '0' && ch <= '9') v = ch - '0';
                        else if (ch >= 'a' && ch <= 'f') v = ch - 'a' + 10;
                        if (v < 0) break; lo = (lo << 4) | (uint32_t)v; i++;
                    }
                    if (i < ll && line[i] == '-') {
                        i++;
                        while (i < ll && line[i] != ' ') {
                            char ch = line[i]; int v = -1;
                            if (ch >= '0' && ch <= '9') v = ch - '0';
                            else if (ch >= 'a' && ch <= 'f') v = ch - 'a' + 10;
                            if (v < 0) break; hi = (hi << 4) | (uint32_t)v; i++;
                        }
                    }
                    if (hi > lo && hi - lo >= 0x5d80u && hi - lo <= 0x40000u && i + 4 < ll) {
                        while (i < ll && line[i] == ' ') i++;
                        int rwx = (line[i] == 'r' && line[i + 1] == 'w' && line[i + 2] == 'x');
                        if (rwx) {
                            uint32_t span = hi - lo;
                            for (uint32_t off = 0u; off + 0x5a36u <= span && !found; off += 0x1000u) {
                                const volatile char *p = (const volatile char *)(uintptr_t)(lo + off + 0x5a23u);
                                if (pb_mem_eq18(p, "A7C_ASPECT_MASK_V1")) found = lo + off;
                            }
                        }
                    }
                }
                ll = 0;
            } else if (ll < 190) {
                line[ll++] = c;
            }
        }
    }
    sc3(6, fd, 0, 0);
    return found;
}

/* ---- 删除原图联动删除 CROP/ 同名裁剪图 ---- */
static int pb_hexv(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    return -1;
}
static uint32_t pb_find_fsys(void) {
    char *line = (char *)pb_map_line;
    int ll = 0;
    long fd = sc3(5, (long)"/proc/self/maps", 0, 0);
    if (fd < 0) return 0u;
    char *rb = (char *)pb_map_buf;
    long n = 0;
    uint32_t out = 0u;
    while ((n = sc3(3, fd, (long)rb, 512)) > 0 && !out) {
        for (long k = 0; k < n; k++) {
            char c = rb[k];
            if (c == '\n') {
                line[ll] = 0;
                if (ll > 24 && pb_contains(line, ll, "libInfraFsys.so")) {
                    int i = 0;
                    uint32_t lo = 0;
                    while (i < ll && line[i] != '-') {
                        int v = pb_hexv(line[i]); if (v < 0) break;
                        lo = (lo << 4) | (uint32_t)v; i++;
                    }
                    if (i < ll && line[i] == '-') {
                        i++;
                        while (i < ll && line[i] != ' ') i++;
                        while (i < ll && line[i] == ' ') i++;
                        while (i < ll && line[i] != ' ') i++; /* perms */
                        while (i < ll && line[i] == ' ') i++;
                        uint32_t foff = 0;
                        while (i < ll && line[i] != ' ') {
                            int v = pb_hexv(line[i]); if (v < 0) break;
                            foff = (foff << 4) | (uint32_t)v; i++;
                        }
                        uint32_t base = lo - foff;
                        uint32_t magic = *(const volatile uint32_t *)(uintptr_t)base;
                        uint32_t s0 = *(const volatile uint32_t *)(uintptr_t)(base + 0x1a1dcu);
                        uint32_t s1 = *(const volatile uint32_t *)(uintptr_t)(base + 0x1a1e0u);
                        uint32_t st0 = *(const volatile uint32_t *)(uintptr_t)(base + 0x1b004u);
                        uint32_t st1 = *(const volatile uint32_t *)(uintptr_t)(base + 0x1b008u);
                        if (magic == 0x464c457fu &&
                            s0 == PB_FSYS_REMOVE_SIG0 && s1 == PB_FSYS_REMOVE_SIG1 &&
                            st0 == PB_FSYS_STAT_SIG0 && st1 == PB_FSYS_STAT_SIG1) {
                            out = base;
                        }
                    }
                }
                ll = 0;
            } else if (ll < 190) {
                line[ll++] = c;
            }
        }
    }
    sc3(6, fd, 0, 0);
    return out;
}
static void pb_make_orig(char *dst, uint32_t folder, const char *nm) {
    int i = 0;
    char d = (char)pb_drive_ch;
    if (d < 'A' || d > 'D') d = 'B';
    dst[i++] = d; dst[i++] = ':';
    static const char p0[] = "/DCIM/";
    for (int k = 0; p0[k]; k++) dst[i++] = p0[k];
    uint32_t v = folder;
    uint32_t h = 0u, t = 0u;
    while (v >= 100u) { v -= 100u; h++; }
    while (v >= 10u) { v -= 10u; t++; }
    dst[i++] = (char)('0' + (h & 0xFu));
    dst[i++] = (char)('0' + (t & 0xFu));
    dst[i++] = (char)('0' + (v & 0xFu));
    static const char p1[] = "MSDCF/";
    for (int k = 0; p1[k]; k++) dst[i++] = p1[k];
    for (int k = 0; k < 12; k++) dst[i++] = nm[k];
    dst[i] = 0;
}
static void pb_make_crop(char *dst, const char *nm) {
    int i = 0;
    char d = (char)pb_drive_ch;
    if (d < 'A' || d > 'D') d = 'B';
    dst[i++] = d; dst[i++] = ':';
    static const char p[] = "/CROP/";
    for (int k = 0; p[k]; k++) dst[i++] = p[k];
    for (int k = 0; k < 12; k++) dst[i++] = nm[k];
    dst[i] = 0;
}

static void pb_dq_pop(uint32_t idx) {
    uint32_t n = pb_dq_n;
    if (n > PB_DQ_MAX) n = PB_DQ_MAX;
    if (idx >= n) return;
    for (uint32_t i = idx; i + 1u < n; i++) {
        for (int k = 0; k < 13; k++) pb_dq_nm[i][k] = pb_dq_nm[i + 1u][k];
        pb_dq_due[i] = pb_dq_due[i + 1u];
        pb_dq_retry[i] = pb_dq_retry[i + 1u];
    }
    n--;
    pb_dq_n = n;
}
static int pb_dq_find(const char *nm) {
    uint32_t n = pb_dq_n;
    if (n > PB_DQ_MAX) n = PB_DQ_MAX;
    for (uint32_t i = 0; i < n; i++) {
        if (pb_name_eq(pb_dq_nm[i], nm)) return (int)i;
    }
    return -1;
}
static void pb_dq_enqueue(const char *nm, uint32_t now, uint32_t delay) {
    if (!pb_name_ok_any((const volatile char *)nm)) return;
    char jm[13]; pb_to_jpg(jm, (const volatile char *)nm);
    uint32_t n = pb_dq_n;
    if (n > PB_DQ_MAX) n = PB_DQ_MAX;
    for (uint32_t i = 0; i < n; i++) {
        if (pb_name_eq(pb_dq_nm[i], jm)) return;
    }
    if (n >= PB_DQ_MAX) {
        pb_dq_pop(0u);
        n = PB_DQ_MAX - 1u;
    }
    for (int k = 0; k < 13; k++) pb_dq_nm[n][k] = jm[k];
    pb_dq_due[n] = now + delay;
    pb_dq_retry[n] = 0u;
    pb_dq_n = n + 1u;
}
static void pb_db_rewrite(void) {
    long fd = sc3(5, (long)PB_MAP_PATH, 0x241, 0644);
    if (fd < 0) return;
    uint32_t n = pb_db_n;
    if (n > PB_DB_MAX) n = PB_DB_MAX;
    for (uint32_t i = 0; i < n; i++) {
        char line[24]; int p = 0;
        for (int k = 0; k < 12; k++) line[p++] = pb_db[i].nm[k];
        line[p++] = ' '; line[p++] = (char)('0' + (pb_db[i].ratio & 0xFu));
        line[p++] = ' '; line[p++] = (char)('0' + (pb_db[i].guide & 0xFu));
        line[p++] = ' '; line[p++] = (char)('0' + (pb_db[i].style & 0xFu));
        line[p++] = '\n';
        sc3(4, fd, (long)line, (long)p);
    }
    sc3(6, fd, 0, 0);
}
static void pb_db_remove(const char *nm) {
    int idx = pb_db_find(nm);
    if (idx < 0) return;
    uint32_t n = pb_db_n;
    if (n > PB_DB_MAX) n = PB_DB_MAX;
    for (uint32_t i = (uint32_t)idx; i + 1u < n; i++) {
        for (int k = 0; k < 13; k++) pb_db[i].nm[k] = pb_db[i + 1u].nm[k];
        pb_db[i].ratio = pb_db[i + 1u].ratio;
        pb_db[i].guide = pb_db[i + 1u].guide;
        pb_db[i].style = pb_db[i + 1u].style;
    }
    if (n) n--;
    pb_db_n = n;
    pb_db_rewrite();
}
static void pb_del_observe(uint32_t now) {
    uint32_t gate = rd32(LIBOBJ_REF_BASE + 0x13E90D0u, 0);
    int pb = pb2_pb();
    int active = 0;
    char cur[13];
    if (gate == 0x100u && pb == 1) {
        const volatile char *p = (const volatile char *)(uintptr_t)0x00167abau;
        if (pb_name_ok_any(p)) {
            for (int k = 0; k < 12; k++) cur[k] = p[k];
            cur[12] = 0;
            active = 1;
        }
    }
    if (active) {
        if (pb_obs_active && !pb_name_eq(pb_obs_nm, cur)) {
            char old[13];
            for (int k = 0; k < 13; k++) old[k] = pb_obs_nm[k];
            pb_dq_enqueue(old, now, 150u);
            pb_obs_since = now;
        }
        if (!pb_obs_active) pb_obs_since = now;
        for (int k = 0; k < 13; k++) pb_obs_nm[k] = cur[k];
        pb_obs_active = 1u;
        /* 兼容“删掉最后一张后画面停在旧文件名”的情况：同一张遮罩照片停留数秒也复查一次 */
        if ((uint32_t)(now - pb_obs_since) >= 3000u &&
            (uint32_t)(now - pb_obs_enq_ms) >= 6000u) {
            pb_obs_enq_ms = now;
            pb_dq_enqueue(cur, now, 0u);
        }
    } else if (pb_obs_active) {
        char old[13];
        for (int k = 0; k < 13; k++) old[k] = pb_obs_nm[k];
        pb_obs_active = 0u;
        pb_dq_enqueue(old, now, 150u);
    }
}
/* 删除原图后，AspectCrop 会把上一张当成新照片重新裁切；同步它的已处理目标并取消等待 */
static void pb_suppress_ac_recrop(const char *nm, pb_fsys_stat_t fstat) {
    if (!pb_ac_base) return;
    uint32_t ab = pb_ac_base + 0x5d80u;
    volatile char *tgt = (volatile char *)(uintptr_t)(ab + 0x128u);
    for (int k = 0; k < 12; k++) if (tgt[k] != nm[k]) return;
    char nx[13]; int have = 0;
    if (pb_obs_active && pb_name_ok_any(pb_obs_nm) && !pb_stem_eq(pb_obs_nm, nm)) {
        pb_to_jpg(nx, pb_obs_nm); have = 1;
    }
    if (!have) {
        int v = 0;
        for (int k = 3; k <= 7; k++) v = v * 10 + (nm[k] - '0');
        char c[13];
        for (int k = 0; k < 13; k++) c[k] = nm[k];
        static const int pw[5] = { 10000, 1000, 100, 10, 1 };
        for (int step = 0; step < 12; step++) {
            v--;
            if (v <= 0) break;
            int x = v;
            for (int k = 0; k < 5; k++) {
                int d = 0;
                while (x >= pw[k]) { x -= pw[k]; d++; }
                c[3 + k] = (char)('0' + d);
            }
            pb_make_orig(pb_path_orig, pb_orig_folder, c);
            if (fstat(pb_path_orig, (void *)(uintptr_t)pb_stat_buf) == 0) {
                for (int k = 0; k < 13; k++) nx[k] = c[k];
                have = 1; break;
            }
        }
    }
    volatile unsigned char *st = (volatile unsigned char *)(uintptr_t)(ab + 0xa4u);
    if (*st == 1u) { *st = 0; st[1] = 0; st[2] = 0; st[3] = 0; }
    *(volatile unsigned char *)(uintptr_t)(ab + 0x105u) = 1u;
    if (!have) return;
    for (int k = 0; k < 32; k++) tgt[k] = 0;
    for (int k = 0; k < 12; k++) tgt[k] = nx[k];
}
/* 兜底巡检：队列空闲时每 500ms 查一条已记录的遮罩照片记录——
 * 若 DCIM 里的原图已不在而 CROP/ 同名裁切图还在，就入队删掉。
 * 覆盖：相册批量删除/连删、文件名观测漏判、删完画面不换名等情况。 */
static void pb_reconcile(uint32_t now, pb_fsys_stat_t fstat) {
    uint32_t n = pb_db_n;
    if (n > PB_DB_MAX) n = PB_DB_MAX;
    if (!n) return;
    if ((uint32_t)(now - pb_rec_ms) < 500u) return;
    pb_rec_ms = now;
    if (pb_rec_i >= n) pb_rec_i = 0u;
    uint32_t i = pb_rec_i;
    pb_rec_i = i + 1u;
    char nm[13];
    for (int k = 0; k < 12; k++) nm[k] = pb_db[i].nm[k];
    nm[12] = 0;
    if (pb_dq_find(nm) >= 0) return;                         /* 已在删除队列里等它 */
    if (pb_obs_active && pb_name_eq(pb_obs_nm, nm)) return;  /* 正在回放查看的这一张 */
    pb_make_orig(pb_path_orig, pb_orig_folder, nm);
    if (fstat(pb_path_orig, (void *)(uintptr_t)pb_stat_buf) == 0) return;  /* 原图还在 */
    pb_make_crop(pb_path_crop, nm);
    if (fstat(pb_path_crop, (void *)(uintptr_t)pb_stat_buf) != 0) {
        /* 原图和裁切图都不在了：只清记录 */
        pb_log_name('D', now, nm, 0u, 0u, 0u, 0u);
        pb_db_remove(nm);
        pb_rec_i = 0u;
        return;
    }
    pb_log_name('Z', now, nm, 0u, 0u, 0u, 0u);
    pb_dq_enqueue(nm, now, 0u);
}
static void pb_del_work(uint32_t now) {
    if (!pb_fsys_base) {
        if (!pb_fsys_tried || (uint32_t)(now - pb_fsys_tried) >= 3000u) {
            pb_fsys_tried = now ? now : 1u;
            pb_fsys_base = pb_find_fsys();
        }
        if (!pb_fsys_base) return;
    }
    uint32_t base = pb_fsys_base;
    pb_fsys_stat_t fstat = (pb_fsys_stat_t)(uintptr_t)(base + PB_FSYS_STAT_OFF);
    pb_fsys_remove_t fremove = (pb_fsys_remove_t)(uintptr_t)(base + PB_FSYS_REMOVE_OFF);
    /* 首次使用前确认盘符和 DCIM 子目录：每次只试一个候选，避免长时间占用 UI 线程 */
    if (!pb_orig_ok) {
        if (!pb_obs_active) return;
        if (pb_orig_probe_ms && (int32_t)(now - pb_orig_probe_ms) < 0) return;
        pb_orig_probe_ms = now + 500u;
        uint32_t di = pb_probe_di;
        uint32_t off = pb_probe_off;
        if (di >= 4u) { di = 0u; off = 0u; }
        static const char drv[4] = { 'B', 'A', 'C', 'D' };
        pb_drive_ch = (uint32_t)(unsigned char)drv[di];
        uint32_t d = 100u + off;
        off++;
        if (off >= 10u) { off = 0u; di++; if (di >= 4u) di = 0u; }
        pb_probe_di = di; pb_probe_off = off;
        char probe[13];
        for (int k = 0; k < 13; k++) probe[k] = pb_obs_nm[k];
        pb_make_orig(pb_path_orig, d, probe);
        int pr = fstat(pb_path_orig, (void *)(uintptr_t)pb_stat_buf);
        if (pr == 0) {
            pb_orig_ok = 1u;
            pb_orig_folder = d;
            pb_log_name('V', now, probe, (uint32_t)d, (uint32_t)pb_drive_ch, 0u, 0u);
        }
        return;
    }
    uint32_t n = pb_dq_n;
    if (n > PB_DQ_MAX) { n = PB_DQ_MAX; pb_dq_n = n; }

    if (n && (int32_t)(now - pb_del_next_ms) >= 0) {
        int idx = -1;
        for (uint32_t i = 0; i < n; i++) {
            if ((int32_t)(now - pb_dq_due[i]) >= 0) { idx = (int)i; break; }
        }
        if (idx >= 0) {
            char nm[13];
            for (int k = 0; k < 13; k++) nm[k] = pb_dq_nm[idx][k];
            pb_make_orig(pb_path_orig, pb_orig_folder, nm);
            pb_make_crop(pb_path_crop, nm);
            pb_del_next_ms = now + 100u;
            int r1 = fstat(pb_path_orig, (void *)(uintptr_t)pb_stat_buf);
            if (r1 == 0) {
                /* 原图还在：可能只是普通翻页，也可能相机删除还没落盘。
                 * 先别丢，随后每 250ms 复查一次，最多 24 次（约 6 秒）；一直还在才当翻页丢弃。 */
                uint32_t rt = pb_dq_retry[idx] + 1u;
                pb_dq_retry[idx] = rt;
                if (rt == 1u || rt >= 24u) pb_log_name('R', now, nm, rt, 0u, 0u, 0u);
                if (rt >= 24u) pb_dq_pop((uint32_t)idx);
                else pb_dq_due[idx] = now + 250u;
            } else {
                pb_dq_retry[idx] = 0u;
                pb_suppress_ac_recrop(nm, fstat);
                int r2 = fstat(pb_path_crop, (void *)(uintptr_t)pb_stat_buf);
                if (r2 != 0) {
                    if (pb_db_find(nm) >= 0) pb_log_name('G', now, nm, 0u, (uint32_t)r1, (uint32_t)r2, 0u);
                    pb_db_remove(nm);
                    pb_dq_pop((uint32_t)idx);
                } else {
                    int rr = fremove(pb_path_crop);
                    if (rr == 0) {
                        pb_log_name('K', now, nm, 0u, 0u, 0u, 0u);
                        pb_db_remove(nm);
                        pb_dq_pop((uint32_t)idx);
                    } else {
                        uint32_t rt = pb_dq_retry[idx] + 1u;
                        pb_dq_retry[idx] = rt;
                        pb_log_name('X', now, nm, rt, (uint32_t)rr, 0u, 0u);
                        if (rt >= 4u) pb_dq_pop((uint32_t)idx);
                        else pb_dq_due[idx] = now + 2000u;
                    }
                }
            }
        }
    }
    if (pb_dq_n == 0u) pb_reconcile(now, fstat);
}
/* 原生三分线控件（ACT_IconGridLine）vtable：viewUnified2 基址固定 0x162a0000。
 * 拍摄界面激活时在 [heap] 里只有一个实例，第一字就是该 vtable 指针。 */
#define PB_GRID_VPTR 0x16e01f50u
static volatile uint32_t pb_gscan_pos __attribute__((section(".data.pb")));
static volatile uint32_t pb_gscan_end __attribute__((section(".data.pb")));
static volatile uint32_t pb_gscan_next __attribute__((section(".data.pb")));
/* 每次只扫 2MB，避免在 UI 刷新线程里长时间阻塞导致卡顿/看门狗重启。 */
static uint32_t pb_grid_scan_step(void) {
    char *line = (char *)pb_map_line;
    int ll = 0;
    uint32_t pos = pb_gscan_pos, end = pb_gscan_end;
    if (pos >= end) {
        uint32_t threshold = pb_gscan_next;
        uint32_t firstlo = 0u, firsthi = 0u, flo = 0u, fhi = 0u;
        long fd = sc3(5, (long)"/proc/self/maps", 0, 0);
        if (fd < 0) return 0u;
        char *rb = (char *)pb_map_buf;
        long n = 0;
        while ((n = sc3(3, fd, (long)rb, 512)) > 0 && !flo) {
            for (long k = 0; k < n; k++) {
                char c = rb[k];
                if (c == '\n') {
                    line[ll] = 0;
                    if (ll > 12) {
                        uint32_t lo = 0, hi = 0; int i = 0;
                        while (i < ll && line[i] != '-') {
                            char ch = line[i]; int v = -1;
                            if (ch >= '0' && ch <= '9') v = ch - '0';
                            else if (ch >= 'a' && ch <= 'f') v = ch - 'a' + 10;
                            if (v < 0) break; lo = (lo << 4) | (uint32_t)v; i++;
                        }
                        if (i < ll && line[i] == '-') {
                            i++;
                            while (i < ll && line[i] != ' ') {
                                char ch = line[i]; int v = -1;
                                if (ch >= '0' && ch <= '9') v = ch - '0';
                                else if (ch >= 'a' && ch <= 'f') v = ch - 'a' + 10;
                                if (v < 0) break; hi = (hi << 4) | (uint32_t)v; i++;
                            }
                        }
                        if (hi > lo && hi - lo <= 0x800000u && i + 4 < ll) {
                            while (i < ll && line[i] == ' ') i++;
                            int rwp = (line[i] == 'r' && line[i + 1] == 'w' && line[i + 3] == 'p');
                            if (rwp && !pb_contains(line, ll, "/dev/mem")) {
                                if (!firstlo) { firstlo = lo; firsthi = hi; }
                                if (lo >= threshold) { flo = lo; fhi = hi; }
                            }
                        }
                    }
                    ll = 0;
                } else if (ll < 190) {
                    line[ll++] = c;
                }
            }
        }
        sc3(6, fd, 0, 0);
        if (!flo) { flo = firstlo; fhi = firsthi; }
        if (!flo) { pb_gscan_next = 0u; return 0u; }
        pos = flo; end = fhi;
        pb_gscan_pos = pos;
        pb_gscan_end = end;
    }
    uint32_t chunk_end = pos + 0x200000u;
    if (chunk_end > end || chunk_end < pos) chunk_end = end;
    uint32_t found = 0u;
    for (uint32_t a = pos; a + 4u <= chunk_end; a += 4u) {
        if (rd32(a, 0u) == PB_GRID_VPTR) { found = a; break; }
    }
    if (found) {
        pb_gscan_pos = pb_gscan_end = 0u;
        pb_gscan_next = 0u;
        return found;
    }
    pb_gscan_pos = chunk_end;
    pb_gscan_next = chunk_end;
    if (chunk_end >= end) {
        pb_gscan_pos = pb_gscan_end = 0u;
        pb_gscan_next = end;
    }
    return 0u;
}
static void pb_native_grid_tick(volatile struct a7c2_state *s, uint32_t gate, int menu) {
    int shooting = (gate != 0x100u && menu == 0 && !s->visible);
    int want_hide = shooting && pb_cfg_valid && pb_cfg_toggle == 1u && pb_cfg_guide == 2u;
    if (s->pb_grid_addr && rd32(s->pb_grid_addr, 0u) != PB_GRID_VPTR) {
        s->pb_grid_addr = 0u;
        s->pb_grid_hidden = 0u;
        pb_gscan_pos = pb_gscan_end = 0u;
        pb_gscan_next = 0u;
    }
    if (!shooting) {
        if (s->pb_grid_hidden && s->pb_grid_addr) {
            ((void (*)(void *, int))FN_WGT_SET_SELF_DISP)((void *)(uintptr_t)s->pb_grid_addr, 1);
            ((void (*)(void *, int))FN_WGT_SET_DISP)((void *)(uintptr_t)s->pb_grid_addr, 1);
        }
        s->pb_grid_hidden = 0u;
        return;
    }
    if (!s->pb_grid_addr) {
        s->pb_grid_addr = pb_grid_scan_step();
        if (!s->pb_grid_addr) return;
    }
    /* 显示状态有两处：+0x15c 有效显示（setDispState）与 +0x15d 自身显示
     * （setSelfDispState）。遮罩/AspectCrop 会把后者清 0，所以两处都要纠偏。 */
    uint32_t want = want_hide ? 0u : 1u;
    uint32_t cur = rd32(s->pb_grid_addr, 0x15cu);
    if ((cur & 0xFFu) != want) {
        ((void (*)(void *, int))FN_WGT_SET_DISP)((void *)(uintptr_t)s->pb_grid_addr, (int)want);
    }
    if (((cur >> 8) & 0xFFu) != want) {
        ((void (*)(void *, int))FN_WGT_SET_SELF_DISP)((void *)(uintptr_t)s->pb_grid_addr, (int)want);
    }
    s->pb_grid_hidden = want_hide ? 1u : 0u;
}
static void pb_ac_tick(uint32_t now) {
    if (!pb_ac_base) {
        if ((uint32_t)(now - pb_ac_scan_ms) < 1000u) return;
        pb_ac_scan_ms = now;
        uint32_t b = pb_find_ac();
        if (!b) return;
        pb_ac_base = b;
        pb_ac_last0 = pb_ac_last1 = pb_ac_last2 = pb_ac_last3 = pb_ac_last4 = pb_ac_last5 = 0xFFFFFFFFu;
    }
    uint32_t b = pb_ac_base;
    uint32_t v0 = rd32(b, 0x1cu);
    uint32_t v1 = rd32(b, 0x24u);
    uint32_t v2 = rd32(b, 0x28u);
    uint32_t v3 = rd32(b, 0x30u);
    uint32_t v4 = rd32(b, 0x34u);
    uint32_t v5 = rd32(b, 0x38u);
    if ((v0|v1|v2|v3|v4|v5) != (pb_ac_last0|pb_ac_last1|pb_ac_last2|pb_ac_last3|pb_ac_last4|pb_ac_last5) ||
        v0 != pb_ac_last0 || v1 != pb_ac_last1 || v2 != pb_ac_last2 ||
        v3 != pb_ac_last3 || v4 != pb_ac_last4 || v5 != pb_ac_last5) {
        pb_ac_last0 = v0; pb_ac_last1 = v1; pb_ac_last2 = v2;
        pb_ac_last3 = v3; pb_ac_last4 = v4; pb_ac_last5 = v5;
    }
}
static void pb_init_once(void) {
    if (pb_init_done) return;
    pb_init_done = 1u;
    uint32_t gate = rd32(LIBOBJ_REF_BASE + 0x13E90D0u, 0);
}
static void pb_evt(uint32_t id) { (void)id; }
static void pb_tick(void) {
    uint32_t now = now_ms();
    if ((uint32_t)(now - pb_snap_ms) < 250u) return;
    pb_snap_ms = now;
    pb_capture_tick(now);
    pb_overlay_tick(A7C2_STATE, now);
    pb_del_observe(now);
    pb_del_work(now);
}
#endif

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
            /* 从原生子屏幕（如"隐私声明"）返回靠的是「确认」，不只是 MENU。
             * 两者都当作"该恢复了"的触发：tick 里会再确认一次状态才真正恢复。*/
            if (id == KEY_MENU_PRESS || id == KEY_ENTER_PRESS) s->sub_resume_ms = 1u;
            return a7c2_orig_evq_push(queue, ev);
        }
        if (s->visible) {
            a7c2_trace_ev(s, "KEY", id);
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

/* 回放时在相册照片上叠加该照片拍摄时的遮罩辅助框 */
static uint32_t pb_udiv(uint32_t a, uint32_t b) {
    if (!b) return 0u;
    uint32_t q = 0u, r = 0u;
    for (int i = 31; i >= 0; i--) {
        r = (r << 1) | ((a >> i) & 1u);
        if (r >= b) { r -= b; q |= (1u << i); }
    }
    return q;
}
static const unsigned short PB_RAT_NUM[9] = {17, 65, 239, 47, 7, 7, 5, 4, 9};
static const unsigned short PB_RAT_DEN[9] = { 6, 24, 100, 20, 3, 6, 4, 5, 16};
static void pb_overlay_tick(volatile struct a7c2_state *s, uint32_t now) {
    (void)now;
    if (!s->pb_layer) return;
    int show = 0, mode = 0;
    volatile struct pb_rec *rec = 0;
    int ratio = 0, guide = 0, style = 0;
    uint32_t gate = rd32(LIBOBJ_REF_BASE + 0x13E90D0u, 0);
    int pb = pb2_pb();
    int menu = pb2_menu();
    if (0) pb_native_grid_tick(s, gate, menu);
    char nm[13];
    uint32_t hash = 2166136261u;
    if (gate == 0x100u && pb == 1 && menu == 0 && !s->visible) {
        const volatile char *p = (const volatile char *)(uintptr_t)0x00167abau;
        if (pb_name_ok_any(p)) {
            for (int k = 0; k < 12; k++) {
                nm[k] = p[k];
                hash ^= (uint8_t)nm[k];
                hash *= 16777619u;
            }
            nm[12] = 0;
            int idx = pb_db_find(nm);
            if (idx >= 0) {
                ratio = (int)pb_db[idx].ratio;
                guide = (int)pb_db[idx].guide;
                style = (int)pb_db[idx].style;
                if (ratio >= 0 && ratio <= 8 && guide >= 0 && guide <= 2) {
                    show = 1;
                    mode = 1;
                    hash ^= (uint32_t)ratio * 131u + (uint32_t)guide * 17u + (uint32_t)style * 3u;
                    hash *= 16777619u;
                }
            }
        }
    }
    /* 拍摄界面：遮罩选项已加载且辅线不是「三分线」时，自绘全画幅三分线与原生线对齐，
     * 这样遮罩开启时仍有三分线（原生线被遮罩隐藏也能共存）；辅线选「三分线」时由遮罩自己画。 */
    if (!show && menu == 0 && !s->visible && gate != 0x100u &&
        pb_ac_base && pb_cfg_valid && pb_cfg_guide != 2u) {
        show = 1;
        mode = 2;
        hash = 0x4C495645u;
    }
    if (!show) {
        if (s->pb_ov_on) {
            ((bool_fn)FN_LAYER_SET_ACTIVE)(s->pb_layer, 0);
            s->pb_ov_on = 0u;
            s->pb_ov_hash = 0u;
        }
        return;
    }
    if (s->pb_ov_on && s->pb_ov_hash == hash) {
        return;
    }
    /* 照片 3:2 显示区：640x427 居中（y=26），首次实测后可微调 */
    const int X = 0, Y = 26, W = 640, H = 427;
    static const unsigned char cframe[4] = {255, 255, 255, 240};
    static const unsigned char cthin[4] = {255, 255, 255, 180};
    static const unsigned char ctrans[4] = {0, 0, 0, 0};
    void *p;
    if (mode == 2) {
        /* 拍摄界面 3:2 实时取景区域位于屏幕顶部 y=0..426，是原生三分线的画幅范围；
         * 不能用回放照片居中的 y=26 区域，否则横线会整体下偏 26px。 */
        const int SX = 0, SY = 0, SW = 640, SH = 426;
        int x1 = SX + (int)pb_udiv((uint32_t)SW, 3u);
        int x2 = SX + SW - (int)pb_udiv((uint32_t)SW, 3u);
        int y1 = SY + (int)pb_udiv((uint32_t)SH, 3u);
        int y2 = SY + SH - (int)pb_udiv((uint32_t)SH, 3u);
        p = (void *)s->pb_panels[0]; place_panel(p, x1, SY, 1, SH); style_panel(p, cthin, ctrans, 0.0f);
        p = (void *)s->pb_panels[1]; place_panel(p, x2, SY, 1, SH); style_panel(p, cthin, ctrans, 0.0f);
        p = (void *)s->pb_panels[2]; place_panel(p, SX, y1, SW, 1); style_panel(p, cthin, ctrans, 0.0f);
        p = (void *)s->pb_panels[3]; place_panel(p, SX, y2, SW, 1); style_panel(p, cthin, ctrans, 0.0f);
        for (int k = 4; k < 12; k++) {
            p = (void *)s->pb_panels[k]; place_panel(p, 0, 0, 0, 0); style_panel(p, ctrans, ctrans, 0.0f);
        }
        s->pb_ov_hash = hash;
        s->pb_ov_on = 1u;
        ((bool_fn)FN_LAYER_SET_ACTIVE)(s->pb_layer, 1);
        return;
    }
    uint32_t num = PB_RAT_NUM[ratio], den = PB_RAT_DEN[ratio];
    int fw, fh;
    if ((uint32_t)num * (uint32_t)H >= (uint32_t)den * (uint32_t)W) {
        fw = W;
        fh = (int)pb_udiv((uint32_t)W * den, num);
    } else {
        fh = H;
        fw = (int)pb_udiv((uint32_t)H * num, den);
    }
    if (fw < 4) fw = 4;
    if (fh < 4) fh = 4;
    if (fw > W) fw = W;
    if (fh > H) fh = H;
    int fx = X + (W - fw) / 2;
    int fy = Y + (H - fh) / 2;
    /* 0..3 遮幅压暗（裁切框外四块，先画，避免盖住框线）
     * style: 0=仅构图框(不压暗), 1=45%亮度(压暗55%), 2=75%亮度(压暗25%), 3=纯黑 */
    unsigned int dalpha = 0u;
    if (style == 1) dalpha = 140u;
    else if (style == 2) dalpha = 64u;
    else if (style >= 3) dalpha = 255u;
    unsigned char cdark[4] = {0, 0, 0, (unsigned char)dalpha};
    if (dalpha) {
        int top_h = fy - Y;
        int bot_h = (Y + H) - (fy + fh);
        int left_w = fx - X;
        int right_w = (X + W) - (fx + fw);
        if (top_h < 0) top_h = 0;
        if (bot_h < 0) bot_h = 0;
        if (left_w < 0) left_w = 0;
        if (right_w < 0) right_w = 0;
        p = (void *)s->pb_panels[0]; place_panel(p, X, Y, W, top_h); style_panel(p, cdark, ctrans, 0.0f);
        p = (void *)s->pb_panels[1]; place_panel(p, X, fy + fh, W, bot_h); style_panel(p, cdark, ctrans, 0.0f);
        p = (void *)s->pb_panels[2]; place_panel(p, X, fy, left_w, fh); style_panel(p, cdark, ctrans, 0.0f);
        p = (void *)s->pb_panels[3]; place_panel(p, fx + fw, fy, right_w, fh); style_panel(p, cdark, ctrans, 0.0f);
    } else {
        for (int k = 0; k < 4; k++) {
            p = (void *)s->pb_panels[k]; place_panel(p, 0, 0, 0, 0); style_panel(p, ctrans, ctrans, 0.0f);
        }
    }
    p = (void *)s->pb_panels[4]; place_panel(p, fx, fy, fw, 2); style_panel(p, cframe, ctrans, 0.0f);
    p = (void *)s->pb_panels[5]; place_panel(p, fx, fy + fh - 2, fw, 2); style_panel(p, cframe, ctrans, 0.0f);
    p = (void *)s->pb_panels[6]; place_panel(p, fx, fy, 2, fh); style_panel(p, cframe, ctrans, 0.0f);
    p = (void *)s->pb_panels[7]; place_panel(p, fx + fw - 2, fy, 2, fh); style_panel(p, cframe, ctrans, 0.0f);
    if (guide >= 2) {
        int x1 = fx + (int)pb_udiv((uint32_t)fw, 3u), x2 = fx + (int)pb_udiv((uint32_t)fw * 2u, 3u);
        int y1 = fy + (int)pb_udiv((uint32_t)fh, 3u), y2 = fy + (int)pb_udiv((uint32_t)fh * 2u, 3u);
        p = (void *)s->pb_panels[8]; place_panel(p, x1, fy, 1, fh); style_panel(p, cthin, ctrans, 0.0f);
        p = (void *)s->pb_panels[9]; place_panel(p, x2, fy, 1, fh); style_panel(p, cthin, ctrans, 0.0f);
        p = (void *)s->pb_panels[10]; place_panel(p, fx, y1, fw, 1); style_panel(p, cthin, ctrans, 0.0f);
        p = (void *)s->pb_panels[11]; place_panel(p, fx, y2, fw, 1); style_panel(p, cthin, ctrans, 0.0f);
    } else {
        for (int k = 8; k < 12; k++) {
            p = (void *)s->pb_panels[k]; place_panel(p, 0, 0, 0, 0); style_panel(p, ctrans, ctrans, 0.0f);
        }
    }
    s->pb_ov_hash = hash;
    s->pb_ov_on = 1u;
    ((bool_fn)FN_LAYER_SET_ACTIVE)(s->pb_layer, 1);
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

/* 行号常量（2026-12-15：运行时 getText 识别会崩，已撤回；行序变化时改这里） */
static uint32_t find_sc_row(uint32_t menu, uint32_t rows)
{
    (void)menu; (void)rows;
    return A7C2_SC_ROW;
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

/* ---- 小工具：无 libc，自己转数字 ---- */
static int u_utoa(char *d, uint32_t v)
{
    /* 不用除法：-nostdlib 里 % / 会把 __aeabi_uidivmod 引进来，链接必挂 */
    static const uint32_t P[10] = { 1000000000u, 100000000u, 10000000u, 1000000u,
                                    100000u, 10000u, 1000u, 100u, 10u, 1u };
    int n = 0, i, started = 0;
    for (i = 0; i < 10; i++) {
        uint32_t c = 0;
        while (v >= P[i]) { v -= P[i]; c++; }
        if (c || started || i == 9) { d[n++] = (char)('0' + (int)c); started = 1; }
    }
    d[n] = 0;
    return n;
}
static void u_ms(char *d, uint32_t ms)
{
    uint32_t sec = 0, tenth = 0;
    int n;
    while (ms >= 1000u) { ms -= 1000u; sec++; }
    while (ms >= 100u)  { ms -= 100u; tenth++; }
    n = u_utoa(d, sec);
    d[n++] = '.';
    d[n++] = (char)('0' + (int)tenth);
    d[n++] = 's';
    d[n] = 0;
}
static void u_sec(char *d, uint32_t ms)
{
    uint32_t sec = 0;
    int n;
    while (ms >= 1000u) { ms -= 1000u; sec++; }
    n = u_utoa(d, sec);
    d[n++] = 's';
    d[n] = 0;
}


/* ================= 超采（4K 150M / 1080 10bit 4:2:2） =================
 * 直接从我们原来的 hires.c / hireshd.c 搬过来的补丁字节与位点；
 * 走 /dev/mem 读写，不需要第三方 mod。*/
static const unsigned char HR_W100[20] = { 0x68,0x20,0x17,0x00,0x07,0x00,0x00,0x00,0xAE,0x2F,0x00,0x00,0x05,0x00,0x00,0x00,0x74,0x19,0x03,0x00 };
static const unsigned char HR_W150[20] = { 0x9C,0xB0,0x22,0x00,0x07,0x00,0x00,0x00,0x85,0x47,0x00,0x00,0x05,0x00,0x00,0x00,0x2E,0xA6,0x04,0x00 };
static const unsigned char HR_S_AIC1[6] = { 0x04,0x22,0x12,0x92,0x03,0x32 };
static const unsigned char HR_P_AIC1[6] = { 0x06,0x22,0x12,0x92,0x01,0x32 };
static const unsigned char HR_S_AIC2[6] = { 0x04,0x22,0x24,0x92,0x03,0x32 };
static const unsigned char HR_P_AIC2[6] = { 0x06,0x22,0x24,0x92,0x01,0x32 };
static const unsigned char HR_S_APL0[8] = { 0x01,0x3B,0x04,0x2B,0x1A,0xD8,0xE5,0x4B };
static const unsigned char HR_P_APL0[8] = { 0x00,0x2B,0x1B,0xD0,0x01,0x23,0x17,0xE0 };
static const unsigned char HR_S_IMOLA[26] = { 0x84,0xF8,0x20,0x60,0x84,0xF8,0x21,0x60,0xE3,0x61,0x02,0x23,0x84,0xF8,0x22,0x60,0x84,0xF8,0x23,0x30,0xD5,0xF8,0xB0,0x77,0x00,0x2F };
static const unsigned char HR_P_IMOLA[26] = { 0x26,0x62,0xD5,0xF8,0xB0,0x77,0x00,0x2F,0x08,0xBF,0x5B,0x00,0xE3,0x61,0x02,0x23,0x84,0xF8,0x23,0x30,0x00,0x2F,0x00,0xBF,0x00,0xBF };
static const unsigned char HR_S_MP4[42] = { 0xB9,0xF8,0x04,0x30,0xA0,0xF8,0xEA,0x36,0x07,0xF0,0x08,0xF9,0xB9,0xF8,0x08,0x90,0xA0,0xF8,0xEC,0x96,0x07,0xF0,0x02,0xF9,0x00,0x23,0x80,0xF8,0xE8,0x36,0x07,0xF0,0xFD,0xF8,0xB0,0xF8,0xEA,0x86,0x07,0xF0,0xF9,0xF8 };
static const unsigned char HR_P_MP4[42] = { 0xB9,0xF8,0x04,0x30,0xB9,0xF8,0x08,0x90,0xB3,0xF5,0x70,0x6F,0x04,0xBF,0x40,0xF2,0x80,0x73,0x40,0xF2,0x38,0x49,0xA0,0xF8,0xEA,0x36,0xA0,0xF8,0xEC,0x96,0x98,0x46,0x00,0x23,0x80,0xF8,0xE8,0x36,0x00,0xBF,0x00,0xBF };
static const unsigned char HR_S_PROF[6] = { 0x64,0x33,0x01,0x00,0x05,0x07 };
static const unsigned char HR_P_PROF[6] = { 0x7A,0x33,0x02,0x01,0x04,0x06 };

#define HR_PA_AIC1    0x03971D16u
#define HR_PA_AIC2    0x03971E30u
#define HR_PA_APL0    0x0393C3AAu
#define HR_PA_IMOLA   0x03A11488u
#define HR_PA_MP4     0x0395F700u
#define HR_PA_PROF    0x03EA59CDu
#define HR_PA_RATE    0x03EA59E0u

static int hr_rd(uint32_t pa, unsigned char *buf, uint32_t n)
{
    long f = sc3(5, (long)"/dev/mem", 0, 0);
    uint32_t done = 0;
    if (f < 0) return -1;
    if (sc3(19, f, (long)pa, 0) < 0) { sc3(6, f, 0, 0); return -2; }
    while (done < n) {
        long r = sc3(3, f, (long)(buf + done), (long)(n - done));
        if (r <= 0) { sc3(6, f, 0, 0); return -3; }
        done += (uint32_t)r;
    }
    sc3(6, f, 0, 0);
    return 0;
}
static int hr_wr(uint32_t pa, const unsigned char *buf, uint32_t n)
{
    long f = sc3(5, (long)"/dev/mem", 1, 0);
    uint32_t done = 0;
    if (f < 0) return -1;
    if (sc3(19, f, (long)pa, 0) < 0) { sc3(6, f, 0, 0); return -2; }
    while (done < n) {
        long r = sc3(4, f, (long)(buf + done), (long)(n - done));
        if (r <= 0) { sc3(6, f, 0, 0); return -3; }
        done += (uint32_t)r;
    }
    sc3(6, f, 0, 0);
    return 0;
}
static int hr_eq(const unsigned char *a, const unsigned char *b, uint32_t n)
{
    uint32_t i; for (i = 0; i < n; i++) if (a[i] != b[i]) return 0; return 1;
}
static int hr_state_4k(void)
{
    unsigned char b[20];
    if (hr_rd(HR_PA_RATE, b, 20) != 0) return -1;
    if (hr_eq(b, HR_W150, 20)) return 1;
    if (hr_eq(b, HR_W100, 20)) return 0;
    return -1;
}
static int hr_state_hd(void)
{
    unsigned char b[6];
    if (hr_rd(HR_PA_PROF, b, 6) != 0) return -1;
    if (hr_eq(b, HR_P_PROF, 6)) return 1;
    if (hr_eq(b, HR_S_PROF, 6)) return 0;
    return -1;
}
static void hr_apply_4k(int on)
{
    (void)hr_wr(HR_PA_AIC1,  HR_S_AIC1, 6);
    (void)hr_wr(HR_PA_AIC2,  HR_S_AIC2, 6);
    (void)hr_wr(HR_PA_APL0,  HR_S_APL0, 8);
    (void)hr_wr(HR_PA_IMOLA, HR_S_IMOLA, 26);
    (void)hr_wr(HR_PA_MP4,   HR_S_MP4, 42);
    (void)hr_wr(HR_PA_PROF,  HR_S_PROF, 6);
    (void)hr_wr(HR_PA_RATE,  on ? HR_W150 : HR_W100, 20);
}
static void hr_apply_hd(int on)
{
    (void)hr_wr(HR_PA_AIC1,  on ? HR_P_AIC1 : HR_S_AIC1, 6);
    (void)hr_wr(HR_PA_AIC2,  on ? HR_P_AIC2 : HR_S_AIC2, 6);
    (void)hr_wr(HR_PA_APL0,  on ? HR_P_APL0 : HR_S_APL0, 8);
    (void)hr_wr(HR_PA_IMOLA, on ? HR_P_IMOLA : HR_S_IMOLA, 26);
    (void)hr_wr(HR_PA_MP4,   on ? HR_P_MP4 : HR_S_MP4, 42);
    (void)hr_wr(HR_PA_PROF,  on ? HR_P_PROF : HR_S_PROF, 6);
}

/* ---- 列表页渲染：一格 = 名称 + 值 ---- */
static void ui_row(volatile struct a7c2_state *s, int rr, const char *nm, const char *val, int em)
{
    int yy = 52 + rr * 60;
    int prs = (s->pressed_hit == HIT_ROW_BASE + rr);
    int foc = (s->focus_col == 2 && (uint32_t)rr == s->ui_sel);
    int sel = ((uint32_t)rr == s->ui_sel);
    (void)em;
    place_panel((void *)s->panels[PNL_ROW0 + rr], 300, yy, 330, 54);
    /* 与原生一致：只有「当前选中行」有底色 */
    style_panel((void *)s->panels[PNL_ROW0 + rr],
                prs ? C_ROW_PRESS : (foc ? C_SONY_ORANGE : (sel ? C_ROW_SEL : C_COL3_BG)),
                C_TRANSPARENT, 0.0f);
    place_label_scaled((void *)s->labels[LBL_ROW_NAME0 + rr], 310, yy + 12, 210, 30, 0.78f, 1.282f, C_WHITE);
    ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_ROW_NAME0 + rr], nm);
    place_label_scaled((void *)s->labels[LBL_ROW_VAL0 + rr], 468, yy + 12, 152, 30, 0.75f, 1.333f, C_VAL);
    ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_ROW_VAL0 + rr], val);
}
static void ui_hide(volatile struct a7c2_state *s, int rr)
{
    place_panel((void *)s->panels[PNL_ROW0 + rr], -400, 0, 1, 1);
    place_label_scaled((void *)s->labels[LBL_ROW_NAME0 + rr], -400, 0, 1, 1, 0.78f, 1.282f, C_DIM);
    place_label_scaled((void *)s->labels[LBL_ROW_VAL0 + rr], -400, 0, 1, 1, 0.75f, 1.333f, C_DIM);
}
/* 插件页的虚拟页列表（快门音页已删除，改用社区 ShutterSound.mod）: 1=插件 3=对焦包围 4=超采 */
static const uint32_t VPG_PAGES[3] = {1u, 3u, 4u};
static uint32_t vpg_cycle(uint32_t cur, int dir)
{
    int idx = 0, i;
    for (i = 0; i < 3; i++) if (VPG_PAGES[i] == cur) { idx = i; break; }
    idx += (dir > 0) ? 1 : -1;
    if (idx < 0) idx = 2;
    if (idx > 2) idx = 0;
    return VPG_PAGES[idx];
}

static void ui_page(volatile struct a7c2_state *s)
{
    char b[16];
    for (int rr = 0; rr < (int)A7C2_SET_ROWS; rr++) ui_hide(s, rr);
    if (s->vpg == 2u) {
        uint32_t vv = s->sfx_vol; if (vv > 2u) vv = 2u;
        ui_row(s, 0, "\xe5\xbf\xab\xe9\x97\xa8\xe9\x9f\xb3", s->sfx_muted ? "OFF" : "ON", 1);
        ui_row(s, 1, "\xe9\x9f\xb3\xe6\x95\x88", s->sfx_has_sd ? (const char *)s->sfx_name : "\xe5\x86\x85\xe7\xbd\xae", 1);
        ui_row(s, 2, "\xe9\x9f\xb3\xe9\x87\x8f",
               (vv == 0u) ? "\xe4\xbd\x8e" : ((vv == 1u) ? "\xe4\xb8\xad" : "\xe9\xab\x98"), 0);
        ui_row(s, 3, "\xe8\xbf\x94\xe5\x9b\x9e", "", 1);
    } else if (s->vpg == 3u) {
        u_utoa(b, s->bkt_n);          ui_row(s, 0, "\xe5\xbc\xa0\xe6\x95\xb0", b, 0);
        u_utoa(b, s->bkt_step);       ui_row(s, 1, "\xe6\xad\xa5\xe8\xbf\x9b", b, 0);
        u_ms(b, s->bkt_wait);         ui_row(s, 2, "\xe9\x97\xb4\xe9\x9a\x94", b, 0);
        u_sec(b, s->bkt_delay);       ui_row(s, 3, "\xe5\x80\x92\xe8\xae\xa1\xe6\x97\xb6", b, 0);
        ui_row(s, 4, "\xe5\xbc\x80\xe5\xa7\x8b", "", 1);
        ui_row(s, 5, "\xe8\xbf\x94\xe5\x9b\x9e", "", 1);
    } else if (s->vpg == 4u) {
        int a4 = hr_state_4k(), ah = hr_state_hd();
        ui_row(s, 0, "\xe8\xb6\x85\xe9\x87\x87 4K",   a4 == 1 ? "ON" : (a4 == 0 ? "OFF" : "?"), 1);
        ui_row(s, 1, "1080 \xe8\xb6\x85\xe9\x87\x87", ah == 1 ? "ON" : (ah == 0 ? "OFF" : "?"), 1);
        ui_row(s, 2, "\xe8\xbf\x94\xe5\x9b\x9e", "", 1);
    }
}

static void bkt_start(volatile struct a7c2_state *s);
static uint32_t bk_next_n(uint32_t n);
static void bk_start(volatile struct a7c2_state *s, uint32_t now);

/* 页2/页3 的行动作：返回 2 = 要关菜单（对焦包围「开始」） */
static int ui_act(volatile struct a7c2_state *s, uint32_t pg, uint32_t r)
{
    if (pg == 2u) {
        if (r == 0u) sfx_toggle();
        else if (r == 1u) { sfx_cycle(); sfx_reload_now(); }
        else if (r == 2u) { int v = sfx_get_vol(); sfx_set_vol(v >= 2 ? 0 : v + 1); }
        else if (r == 3u) s->vpg = 1u;
        return 1;
    }
    if (pg == 3u) {
        if (r == 0u) { s->bkt_n = bk_next_n(s->bkt_n); }
        else if (r == 1u) { s->bkt_step++; if (s->bkt_step > 7u) s->bkt_step = 1u; }
        else if (r == 2u) {
            if (s->bkt_wait >= 2500u) s->bkt_wait = 800u;
            else if (s->bkt_wait == 800u) s->bkt_wait = 1200u;
            else if (s->bkt_wait == 1200u) s->bkt_wait = 1500u;
            else if (s->bkt_wait == 1500u) s->bkt_wait = 2000u;
            else s->bkt_wait = 2500u;
        } else if (r == 3u) {
            if (s->bkt_delay >= 8000u) s->bkt_delay = 3000u;
            else if (s->bkt_delay == 3000u) s->bkt_delay = 5000u;
            else s->bkt_delay = 8000u;
        } else if (r == 4u) {
            bk_start(s, now_ms());   /* 菜单内执行；拍完自己关菜单 */
            return 1;
        } else if (r == 5u) s->vpg = 1u;
        return 1;
    }
    if (pg == 4u) {
        if (r == 0u) hr_apply_4k(hr_state_4k() != 1);
        else if (r == 1u) hr_apply_hd(hr_state_hd() != 1);
        else if (r == 2u) s->vpg = 1u;
        return 1;
    }
    return 0;
}

/* 插件页按键：返回 2=关菜单 / 1=已处理需重绘 / 0=交回原生 / -1=已吃掉 */
static int ui_keys(volatile struct a7c2_state *s, int32_t ph, int32_t pv, uint32_t pok)
{
    a7c2_trace_ev(s, "UIN", ((uint32_t)(ph & 0xf) << 20) | ((uint32_t)(pv & 0xf) << 16)
                            | ((s->vpg & 0xf) << 12) | ((pok & 0xf) << 8) | (s->focus_col & 0xf));
    if (ph < 0) { if (s->focus_col > 0) s->focus_col--; }
    else if (ph > 0) { if (s->focus_col < 2) s->focus_col++; }

    if (s->vpg >= 2u) {
        uint32_t nrows = (s->vpg == 2u) ? 4u : ((s->vpg == 4u) ? 3u : 6u);
        if (pv != 0) {
            if (s->focus_col == 0) return 0;        /* 分类栏：交回原生切分类 */
            if (s->focus_col == 1) {
                s->vpg = vpg_cycle(s->vpg, (int)pv);
                s->ui_sel = 0u;
            } else {
                int ns = (int)s->ui_sel + (int)pv;
                if (ns < 0) ns = (int)nrows - 1;
                if (ns >= (int)nrows) ns = 0;
                s->ui_sel = (uint32_t)ns;
            }
        }
        if (pok) {
            if (s->focus_col < 2) {
                s->focus_col++;
            } else {
                int rc = ui_act(s, s->vpg, s->ui_sel);
                if (rc == 2) return 2;
                if (s->vpg == 2u) sfx_refresh(s);
            }
        }
        return 1;
    }

    /* 页 1：页列/分类栏的上下用来切页，内容列交回原生（那些是真实的 mod 行）*/
    if (pv != 0 && s->focus_col == 1) {
        s->vpg = vpg_cycle(s->vpg, (int)pv);
        s->ui_sel = 0u;
        return 1;
    }
    if (pok && s->focus_col <= 1) { s->focus_col = 2; return 1; }
    if (ph > 0) return 1;          /* 已在最右列：吃掉，别让原生当 OK 用（会退出菜单）*/
    if (ph < 0) return 1;
    return 0;
}

/* 对焦包围起拍：写参数文件，然后关掉菜单（菜单开着相机不吃快门/对焦事件）*/
static void bkt_start(volatile struct a7c2_state *s)
{
    char b[32];
    int n = 0;
    n += u_utoa(b + n, s->bkt_n);      b[n++] = ',';
    n += u_utoa(b + n, s->bkt_step);   b[n++] = ',';
    n += u_utoa(b + n, 900u);          b[n++] = ',';
    n += u_utoa(b + n, 1500u);         b[n++] = ',';
    n += u_utoa(b + n, s->bkt_delay);
    {
        long fd = sc3(5, (long)"/tmp/jiritsu/bkt", SFX_WR, SFX_MODE);
        if (fd >= 0) { sc3(4, fd, (long)b, (long)n); sc3(6, fd, 0, 0); }
    }
    a7c2_trace_ev(s, "BKT", (unsigned)n);
}


/* 原生行绘制（第 1 页 / 普通页共用），抽出来给插件页复用 */
static void draw_native_rows(volatile struct a7c2_state *s, uint32_t menu,
                            uint32_t rows, uint32_t row_sel, int fcol)
{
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
        } else {
            place_panel((void *)s->panels[PNL_ROW0 + r], -400, 0, 1, 1);
            place_label_scaled((void *)s->labels[LBL_ROW_NAME0 + r], -400, 0, 1, 1, 0.78f, 1.282f, C_DIM);
            place_label_scaled((void *)s->labels[LBL_ROW_VAL0 + r], -400, 0, 1, 1, 0.75f, 1.333f, C_DIM);
        }
    }
}

/* ---- Render Pixel-Matched 1:1 Sony A7 IV / A7C II Menu (Photo 2!) ---- */
__attribute__((noinline))
static void a7c2_draw(volatile struct a7c2_state *s, uint32_t mode, uint32_t menu, uint32_t root,
                      uint32_t tab_sel, uint32_t page_sel, uint32_t pages,
                      uint32_t row_sel, uint32_t rows) {
    a7c2_trace(s, "DRAW", (mode << 24) | (tab_sel << 16) | (pages << 8) | rows);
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
        if (tab_sel == 7u && s->vpg >= 2u) {
            int q = 0, z = 0;
            static const char pre[] = "\xe6\x8f\x92\xe4\xbb\xb6 \xe2\x96\xb8 ";
            while (pre[q] && q < 30) { s->ui_title[q] = pre[q]; q++; }
            if (s->vpg == 2u) {
                static const char sg[] = "\xe5\xbf\xab\xe9\x97\xa8\xe9\x9f\xb3";
                while (sg[z] && q < 38) s->ui_title[q++] = sg[z++];
            } else if (s->vpg == 3u) {
                static const char sg[] = "\xe5\xaf\xb9\xe7\x84\xa6\xe5\x8c\x85\xe5\x9b\xb4";
                while (sg[z] && q < 38) s->ui_title[q++] = sg[z++];
            } else {
                static const char sg[] = "\xe8\xb6\x85\xe9\x87\x87";
                while (sg[z] && q < 38) s->ui_title[q++] = sg[z++];
            }
            s->ui_title[q] = 0;
            ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_TOP_CAT], s->ui_title);
        }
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

    /* ---- 插件页：虚拟多页（1 插件 / 2 快门音 / 3 对焦包围）----
     * 原生只给了 1 页，这里自己画页列 + 页内容，全部本地处理，不碰原生节点。*/
    if (tab_sel == 7u) {
        uint32_t pg = s->vpg;
        if (pg != 3u && pg != 4u) pg = 1u;
        for (int r = 0; r < (int)A7C2_PAGE_ROWS; r++) {
            if (r < 3) {
                int yy = 50 + r * 52;
                int act = (VPG_PAGES[r] == pg);
                const char *gname = (r == 0) ? "\xe6\x8f\x92\xe4\xbb\xb6"
                                   : (r == 1) ? "\xe5\xaf\xb9\xe7\x84\xa6\xe5\x8c\x85\xe5\x9b\xb4"
                                              : "\xe8\xb6\x85\xe9\x87\x87";
                place_panel((void *)s->panels[PNL_PAGE0 + r], 94, yy, 196, 48);
                style_panel((void *)s->panels[PNL_PAGE0 + r],
                            act ? (s->focus_col == 1 ? C_SONY_ORANGE : C_ROW_SEL) : C_COL2_BG,
                            act ? C_WHITE : C_TRANSPARENT, act ? 1.0f : 0.0f);
                place_panel((void *)s->panels[PNL_PBADGE0 + r], 99, yy + 10, 24, 28);
                style_panel((void *)s->panels[PNL_PBADGE0 + r], acc, C_TRANSPARENT, 0.0f);
                {
                    char *nt = (char *)s->pnum_txt[r];
                    uint_append(nt, 0, 4, (uint32_t)(r + 1), 0);
                    place_label_scaled((void *)s->labels[LBL_PNUM0 + r], 99, yy + 10, 24, 28, 0.72f, 1.389f, C_WHITE);
                    ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_PNUM0 + r], nt);
                }
                place_label_scaled((void *)s->labels[LBL_PAGE0 + r], 128, yy + 10, 160, 28, 0.75f, 1.333f,
                                   act ? C_WHITE : C_SOFT);
                ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_PAGE0 + r], gname);
            } else {
                place_panel((void *)s->panels[PNL_PAGE0 + r], -200, 0, 1, 1);
                place_panel((void *)s->panels[PNL_PBADGE0 + r], -200, 0, 1, 1);
                place_label_scaled((void *)s->labels[LBL_PNUM0 + r], -200, 0, 1, 1, 0.72f, 1.389f, C_DIM);
                place_label_scaled((void *)s->labels[LBL_PAGE0 + r], -200, 0, 1, 1, 0.75f, 1.333f, C_DIM);
            }
        }
        {
            char *cnt = (char *)s->top_cnt;
            uint32_t pno = (pg == 3u) ? 2u : ((pg == 4u) ? 3u : 1u);
            int cp = uint_append(cnt, 0, 16, pno, 0);
            cp = str_append(cnt, cp, 16, "/3");
            ((text_fn)FN_LABEL_SET_TEXT)((void *)s->labels[LBL_TOP_CNT], cnt);
        }
        if (pg == 3u || pg == 4u) {
            ui_page(s);
            return;
        }
        /* pg == 1：显示现有 mod 行（原生数据） */
        draw_native_rows(s, menu, rows, row_sel, fcol);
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
        } else {
            place_panel((void *)s->panels[PNL_ROW0 + r], -400, 0, 1, 1);
            place_label_scaled((void *)s->labels[LBL_ROW_NAME0 + r], -400, 0, 1, 1, 0.78f, 1.282f, C_DIM);
            place_label_scaled((void *)s->labels[LBL_ROW_VAL0 + r], -400, 0, 1, 1, 0.75f, 1.333f, C_DIM);
        }
    }


}

static int a7c2_hit_test(int x, int y) {
    if (x >= 0 && x <= 140 && y >= 426 && y <= 479) return HIT_BTN_CLASSIC;
    if (x >= 470 && x <= 639 && y >= 426 && y <= 479) return HIT_BTN_CLOSE;
    if (x >= 0 && x <= 90 && y >= 40 && y <= 425) {
        int dy = y - 46;
        if (dy < 0) dy = 0;
        int idx = 0;
        while (dy >= 53 && idx < A7C2_MAX_TABS - 1) { dy -= 53; idx++; }
        return HIT_TAB_BASE + idx;
    }
    if (x >= 91 && x <= 294 && y >= 44 && y <= 425) {
        int dy = y - 50;
        if (dy < 0) dy = 0;
        int idx = 0;
        while (dy >= 52 && idx < A7C2_PAGE_ROWS - 1) { dy -= 52; idx++; }
        return HIT_PAGE_BASE + idx;
    }
    if (x >= 295 && x <= 639 && y >= 44 && y <= 425) {
        int dy = y - 52;
        if (dy < 0) dy = 0;
        int idx = 0;
        while (dy >= 60 && idx < A7C2_SET_ROWS - 1) { dy -= 60; idx++; }
        return HIT_ROW_BASE + idx;
    }
    return HIT_NONE;
}

static void a7c2_set_visible(volatile struct a7c2_state *s, uint32_t menu, int vis) {
    if (vis) {
        a7c2_hide_old_menu(s, menu, 1);
    } else {
        a7c2_hide_old_menu(s, 0u, 0);
    }
    if (s->visible == vis) return;
    s->visible = vis;
    a7c2_set_vis_flag(vis);
    if (s->layer) {
        if (vis) ((unary_fn)FN_LAYER_MOVE_LAST)(s->layer);
        ((bool_fn)FN_LAYER_SET_ACTIVE)(s->layer, vis ? 1 : 0);
    }
    s->pressed_hit = HIT_NONE;
    s->touching = 0u;
    s->drag_mode = 0u;
    s->pending_v = 0;
    s->pending_h = 0;
    s->pending_ok = 0u;
    s->pending_menu = 0u;
    if (vis) s->last_touch_state = 0u;
}

/* Confirm popup option cleanly (exact match to MenuTouchFull.mod: single KEY_ENTER_PRESS, zero hang!). */
static void a7c2_confirm_popup_option(volatile struct a7c2_state *s, uint32_t menu, unsigned r) {
    uint32_t popup = menu + 0xfb20u;
    unsigned top = rd8(popup, 0x648cu);
    unsigned tgt_item = top + r;
    ((void (*)(uint32_t, uint32_t))MT_POPUP_SET_ROW)(popup, r);
    *(volatile uint32_t *)(menu + 0x1fcu) = tgt_item;
    uint32_t view = find_setting_menu_view(menu);
    if (view) {
        *(volatile uint32_t *)(view + 0x16cu) = tgt_item;
        push_key_native(s, KEY_ENTER_PRESS);
    } else {
        ((void (*)(uint32_t))MT_POPUP_CONFIRM)(popup);
    }
    s->last_mode = 0u; /* Force immediate redraw when popup closes and new value appears */
}



/* ===== 对焦包围执行器（放在菜单 tick 里，等同 look203 的 UI 上下文）=====
 * 状态全部存 A7C2_STATE 尾部字段（bss），避免 mod 出现 .data（SMOD v2 拒绝）。
 * 按键用 valloc(QID_MAIN)+snd —— 与 look203.c 完全相同的调用方式。
 */
#define BK_GOT_VALLOC 0x013d4df0u
#define BK_GOT_SND    0x013d5554u
#define BK_QID_MAIN   0x007a0020u

static int bk_send(uint32_t key, uint32_t st, uint32_t ex)
{
    int (*valloc)(uint32_t, void **, uint32_t, uint32_t);
    int (*snd)(uint32_t, void *);
    uint32_t base = (uint32_t)(FN_EVMGR_SLOT - 0x0148d210u);
    void *msg = 0;
    int rc;
    if (!base) return -1;
    valloc = *(int (**)(uint32_t, void **, uint32_t, uint32_t))(uintptr_t)(base + BK_GOT_VALLOC);
    snd    = *(int (**)(uint32_t, void *))(uintptr_t)(base + BK_GOT_SND);
    if (!valloc || !snd) return -2;
    rc = valloc(BK_QID_MAIN, &msg, 16u, 1u);
    if (rc != 0 || !msg) return -3;
    ((uint32_t *)msg)[0] = key;
    ((uint32_t *)msg)[1] = 0u;
    ((uint32_t *)msg)[2] = st;
    ((uint32_t *)msg)[3] = ex;
    __asm__ volatile("dsb" ::: "memory");
    return snd(BK_QID_MAIN, msg);
}

static uint32_t bk_next_n(uint32_t n)
{
    /* 档位 5 / 10 / 15 / 20 / 25 / 30（回到之前的 5 起步） */
    if (n < 5u || n >= 30u) return 5u;
    n += 5u;
    return (n > 30u) ? 30u : n;
}

static void bk_tick(volatile struct a7c2_state *s, uint32_t now)
{
    int32_t d;
    if (!s->bk_run) return;
    d = (int32_t)(now - s->bk_due);
    if (d < 0) return;
    switch (s->bk_ph) {
    case 0:                                   /* S1 半按：MF 下也需要，先唤醒测光/对焦 */
        bk_send(0x1A00000Du, 1u, 0u);
        s->bk_due = now + 60u;
        s->bk_ph = 1;
        break;
    case 1:                                   /* S2 全按 */
        bk_send(0x1A00000Eu, 1u, 0u);
        s->bk_due = now + 80u;
        s->bk_ph = 2;
        break;
    case 2:                                   /* 抬起 S2 + S1 */
        bk_send(0x1A00000Eu, 0u, 0u);
        bk_send(0x1A00000Du, 0u, 0u);
        s->bk_n++;
        a7c2_trace_ev(s, "BKS", s->bk_n);
        if (s->bk_n >= s->bkt_n || s->bkt_n == 0u) {
            s->bk_run = 0;
            break;
        }
        s->bk_ph = 3;
        s->bk_due = now + s->bkt_wait;
        break;
    case 3:                                   /* 对焦步进按下 */
        bk_send(0x1A000025u, 1u, s->bkt_step);
        s->bk_due = now + 80u;
        s->bk_ph = 4;
        break;
    default:                                  /* 对焦步进抬起 */
        bk_send(0x1A000025u, 0u, s->bkt_step);
        s->bk_ph = 0;
        s->bk_due = now + 200u;
        break;
    }
}

static void bk_start(volatile struct a7c2_state *s, uint32_t now)
{
    s->bk_n = 0;
    s->bk_ph = 0;
    s->bk_due = now + (s->bkt_delay ? s->bkt_delay : 3000u);
    s->bk_run = 1;
    a7c2_trace_ev(s, "BKSTART", s->bkt_n);
    /* 立刻回取景界面：倒计时/拍摄过程不挡视野（菜单关闭后 tick 仍在跑）*/
    a7c2_set_visible(s, 0u, 0);
    push_key_native(s, KEY_MENU_PRESS);
    s->cooldown_until = now + 500u;
}

static void a7c2_tick(void *self) {
    volatile struct a7c2_state *s = A7C2_STATE;
    if (s->magic != A7C2_MAGIC || !s->attached) return;
    if (self != (void *)s->ticker_buf || current_tid() != s->tid) return;

    uint32_t now = now_ms();
    if ((now - s->last_tick_ms) < 8u) return;
    s->last_tick_ms = now;
#ifdef A7C2_PROBE
    pb_init_once();
    pb_tick();
#endif

    {
        uint32_t sec = now / 1000u;
        if (sec != s->hb_sec) {
            unsigned mhb = detect_menu_mode(s, 0);
            s->hb_sec = sec;
            a7c2_trace_ev(s, "HB", (unsigned)(mhb * 1000u + (unsigned)s->in_sub * 100u + (unsigned)(s->visible ? 1u : 0u)));
        }
    }
    if (s->bkt_n == 0u && s->bkt_step == 0u) {   /* 首次运行：默认 3 张 / 步进 5 / 间隔1.5s / 倒计时3s */
        s->bkt_n = 5u; s->bkt_step = 5u; s->bkt_wait = 1500u; s->bkt_delay = 3000u;
    }
    bk_tick(s, now);   /* 对焦包围：在菜单 tick 里跑（与 look203 同环境） */

    /* 原生全屏页（隐私声明等）关闭后，原生 UI 会把菜单重新显示并可能把我们的图层压下去：
     * 这里周期性重新置顶 + 重新激活，保证"退出后回到我们的菜单"。*/
    if (s->visible && s->in_sub == 0 && s->layer && (s->last_tick_ms % 512u) < 8u) {
        ((unary_fn)FN_LAYER_MOVE_LAST)(s->layer);
        ((bool_fn)FN_LAYER_SET_ACTIVE)(s->layer, 1);
    }


    uint32_t menu = 0u;
    uint32_t mode = detect_menu_mode(s, &menu);
    if (s->trace_cnt < 20u) a7c2_trace(s, "TIN", mode);

    if (!mode || !menu) {
        /* 菜单已关闭：无条件清掉"让出/等子屏幕"状态。
         * 否则在插件页点过 mod 后，下次打开菜单仍是让出状态 → 看到原生菜单而不是我们的。*/
        a7c2_trace_ev(s, "M0", (unsigned)(mode * 100u + (menu ? 1u : 0u)));
        s->in_sub = 0;
        s->sub_resume_ms = 0u;
        if (!lookup_live_menu(s)) {
            s->hidden_menu = 0u;
            s->classic_bypass = 0;
            s->focus_col = 1;
        }
        a7c2_set_visible(s, 0u, 0);
        return;
    }

    /* Zero-flash handoff: wait up to 300ms after ENTER to see if popup opened (stay visible!) or sub-screen opened (hide!) */
    if (s->in_sub == 1) {
        if (mode == 2u) {
            /* Standard Level-2 Popup opened -> ZERO FLASH (old menu offscreen)! Morph Col 3 to Option Drawer! */
            s->in_sub = 0;
        } else if ((now - s->sub_enter_ms) >= 350u) {
            uint32_t btn = menu + 0x9350u + (s->last_row > 0u ? (s->last_row - 1u) : 0u) * 0x1118u;
            uint32_t cur_val = ((get_u32_fn)FN_LABEL_GET_RESID)((void *)(btn + 0xb60u));
            if (cur_val != s->sub_orig_val) {
                /* Instant inline toggle (e.g. On/Off) -> stay visible & redraw new value! */
                s->in_sub = 0;
                s->last_row = 0u;
            } else {
                /* 只有"真的打开了原生子屏幕"才让出。插件页(tab7)的行是 mod 行，
                 * 点完并不开子屏幕 —— 若在此让出，就会看到原生菜单（用户反馈的"点进去回到原菜单"）。*/
                uint32_t root_chk = rd32(menu, 0x186acu);
                unsigned tchk = 0u;
                int is_mods = 0;
                if (root_chk &&
                    ((int (*)(uint32_t, unsigned *))(MT_NODE_SEL_INDEX))(root_chk, &tchk) == 1 &&
                    tchk == 7u) {
                    is_mods = 1;
                }
                if (is_mods) {
                    s->in_sub = 0;      /* 留在我们自己的菜单里 */
                    s->last_row = 0u;
                    a7c2_hide_old_menu(s, menu, 1);
                } else {
                    s->in_sub = 2;
                    s->sub_resume_ms = 0u;
                    a7c2_set_visible(s, 0u, 0);
                    return;
                }
            }
        } else {
            a7c2_hide_old_menu(s, menu, 1);
            return;
        }
    } else if (s->in_sub == 2) {
        a7c2_trace_ev(s, "S2", (unsigned)(mode * 10u + s->sub_resume_ms));
        if (mode == 2u) {
            s->in_sub = 0;
            s->sub_resume_ms = 0u;
        } else if (s->sub_resume_ms == 1u) {
            s->sub_resume_ms = now + 150u;
            return;
        } else if (s->sub_resume_ms > 1u && (int32_t)(now - s->sub_resume_ms) >= 0) {
            a7c2_trace_ev(s, "RES", mode);
            s->in_sub = 0;
            s->sub_resume_ms = 0u;
        } else {
            if ((int32_t)(now - s->sub_enter_ms) > 3000) {
                a7c2_trace_ev(s, "RESTO", mode);
                s->in_sub = 0;      /* 超时兜底：不让"让出"变成永久 */
                s->sub_resume_ms = 0u;
            } else {
                a7c2_set_visible(s, 0u, 0);
                return;
            }
        }
    }

    if (s->classic_bypass) {
        a7c2_set_visible(s, 0u, 0);
        return;
    }

    uint32_t root = rd32(menu, 0x186acu);
    if (!root || rd32(root, 0u) != MT_VT_SETTING_NODE) {
        a7c2_set_visible(s, 0u, 0);
        return;
    }

    int (*selected_index)(uint32_t, unsigned *) = (void *)MT_NODE_SEL_INDEX;
    int (*indexed_child)(uint32_t, unsigned, uint32_t *) = (void *)MT_NODE_IDX_CHILD;
    int (*set_selected_index)(uint32_t, unsigned) = (void *)MT_NODE_SET_SEL_IDX;

    unsigned tabs = rd32(root, 8u), tab_sel = 0u;
    if (tabs < 1u || tabs > A7C2_MAX_TABS ||
        selected_index(root, &tab_sel) != 1 || tab_sel < 1u || tab_sel > tabs) {
        a7c2_set_visible(s, 0u, 0);
        return;
    }

    /* 插件页(7)原来是直接隐藏、交回原生；现在要在这页上叠快门音行，所以放行。
     * 该页是 mlv2 造的假页，行数不可信 -> 下面夹住 rows，并且触摸绝不越界转原生。 */

    uint32_t tab_node = 0u;
    if (indexed_child(root, tab_sel, &tab_node) != 1 || !tab_node || !rd32(tab_node, 0u)) {
        a7c2_set_visible(s, 0u, 0);
        return;
    }
    unsigned pages = rd32(tab_node, 8u), page_sel = 0u;
    uint32_t page_node = 0u;
    if (pages < 1u || pages > 32u ||
        selected_index(tab_node, &page_sel) != 1 || page_sel < 1u || page_sel > pages ||
        indexed_child(tab_node, page_sel, &page_node) != 1 || !page_node || !rd32(page_node, 0u)) {
        a7c2_set_visible(s, 0u, 0);
        return;
    }
    unsigned rows = rd32(page_node, 8u), row_sel = 0u;
    if (rows < 1u || rows > A7C2_SET_ROWS || selected_index(page_node, &row_sel) != 1) {
        row_sel = 1u;
    }
    if (rows > A7C2_SET_ROWS) rows = A7C2_SET_ROWS;
    /* v7 隐藏第 7 行：SfxCore「～快门音效」排在最后（行 7），插件第 1 页只显示前 6 行；
     * 绘制/触摸( r>=rows )/按键回绕 全部走 rows 变量，一夹全夹住；原生选中若停在 7 则拉回 1。 */
    if (tab_sel == 7u && page_sel == 1u && rows > 6u) {
        rows = 6u;
        if (row_sel > 6u) { (void)set_selected_index(page_node, 1u); row_sel = 1u; }
    }
    {
        uint32_t gv = (tab_sel << 24) | (pages << 12) | rows;
        if (gv != s->got_last) {
            s->got_last = gv;
            a7c2_trace_ev(s, "GOT", gv);
            s->sc_row = (tab_sel == 7u && page_sel == 1u) ? find_sc_row(menu, rows) : 0u;
        }
    }

    uint32_t pop_top = 0u, pop_sel = 0u, pop_tot = 0u;
    if (mode == 2u) {
        uint32_t popup = menu + 0xfb20u;
        int (*popup_get_count)(uint32_t) = (void *)MT_POPUP_GET_COUNT;
        int ti = popup_get_count(popup);
        pop_tot = (ti > 0) ? (uint32_t)ti : 0u;
        pop_top = rd8(popup, 0x648cu);
        pop_sel = rd8(popup, 0x648du);
        if (pop_tot < 1u) {
            a7c2_set_visible(s, 0u, 0);
            return;
        }
    }

    if (tab_sel == 7u && s->sfx_dirty) sfx_refresh(s);

    int need_redraw = 0;
    if (!s->visible) {
        s->page_scroll = 0;
        if (s->focus_col < 0 || s->focus_col > 2) s->focus_col = 1;
        a7c2_sync_page_scroll(s, page_sel, pages);
        a7c2_trace(s, "FD", row_sel);
        a7c2_draw(s, mode, menu, root, tab_sel, page_sel, pages, row_sel, rows);
        a7c2_set_visible(s, menu, 1);
        a7c2_trace(s, "VIS", 1);
        s->last_mode = mode;
        s->last_tab = tab_sel;
        s->last_page = page_sel;
        s->last_row = row_sel;
        s->last_pages_cnt = pages;
        s->last_rows_cnt = rows;
        s->last_pop_top = pop_top;
        s->last_pop_sel = pop_sel;
        s->last_pop_tot = pop_tot;
        s->last_focus_col = s->focus_col;
        s->cooldown_until = now + 40u;
        return;
    }

    /* Keep old menu hidden at GPU level while MenuA7C2 is active */
    a7c2_hide_old_menu(s, menu, 1);

    /* ---- 1. Hardware D-Pad & Wheel (1:1 Sony A7 IV / A7C II 3-Column Nav) ---- */
    if (s->pending_menu) {
        s->pending_menu = 0u;
        s->pending_v = 0;
        s->pending_h = 0;
        s->pending_ok = 0u;
        if (mode == 2u) {
            uint32_t view = find_setting_menu_view(menu);
            if (view) push_key_native(s, KEY_MENU_PRESS);
            else ((void (*)(uint32_t))MT_POPUP_CANCEL)(menu);
            s->cooldown_until = now + 140u;
            return;
        }
        a7c2_set_visible(s, 0u, 0);
        push_key_native(s, KEY_MENU_PRESS);
        s->cooldown_until = now + 200u;
        return;
    }

    int32_t pv = s->pending_v;
    int32_t ph = s->pending_h;
    uint32_t pok = s->pending_ok;
    s->pending_v = 0;
    s->pending_h = 0;
    s->pending_ok = 0u;

    if (mode == 2u) {
        uint32_t popup = menu + 0xfb20u;
        uint32_t view = find_setting_menu_view(menu);
        if (ph < 0) {
            if (view) push_key_native(s, KEY_MENU_PRESS);
            else ((void (*)(uint32_t))MT_POPUP_CANCEL)(menu);
            s->cooldown_until = now + 140u;
            return;
        }
        if (pv != 0) {
            void (*popup_up)(uint32_t) = (void *)MT_POPUP_UP;
            void (*popup_down)(uint32_t) = (void *)MT_POPUP_DOWN;
            while (pv > 0) { popup_down(menu); pv--; }
            while (pv < 0) { popup_up(menu); pv++; }
            if (view) *(volatile uint32_t *)(view + 0x16cu) = rd32(menu, 0x1fcu);
            need_redraw = 1;
        }
        if (pok) {
            a7c2_confirm_popup_option(s, menu, rd8(popup, 0x648du));
            s->cooldown_until = now + 160u;
            return;
        }
    } else {
        int handled = 0;
        if (tab_sel == 7u) {
            int kr = ui_keys(s, ph, pv, pok);
            a7c2_trace_ev(s, "UK", ((pv & 0xff) << 16) | ((s->vpg & 0xf) << 12) | ((s->focus_col & 0xf) << 8) | (kr & 0xff));
            if (kr == 2) {
                a7c2_set_visible(s, 0u, 0);
                push_key_native(s, KEY_MENU_PRESS);
                s->cooldown_until = now + 400u;
                return;
            }
            if (kr > 0) { handled = 1; need_redraw = 1; }
            else if (kr < 0) handled = 1;
        }
        if (!handled) {
        if (ph < 0) {
            if (s->focus_col > 0) { s->focus_col--; need_redraw = 1; }
        } else if (ph > 0) {
            if (s->focus_col < 2) { s->focus_col++; need_redraw = 1; }
            else pok = 1u;
        }
        if (pv != 0) {
            if (s->focus_col == 0) {
                int32_t r = (int32_t)tab_to_rail(tab_sel) + pv;
                while (r < 0) r += A7C2_MAX_TABS;
                while (r >= A7C2_MAX_TABS) r -= A7C2_MAX_TABS;
                unsigned tgt = RAIL_TO_TAB[r];
                if (tgt <= tabs) {
                    *(volatile uint8_t *)(menu + 0x1d8u) = 0u;
                    if (set_selected_index(root, tgt) == 1) {
                        sync_refresh_full(menu);
                        /* 与触摸点页签同一路：只藏旧菜单 + last_tab=0 触发重画，
                         * 不再对 tab7 做 set_visible(0)（那会让原生菜单画一帧 → 闪）。*/
                        a7c2_hide_old_menu(s, menu, 1);
                        s->last_tab = 0u;
                    }
                }
            } else if (s->focus_col == 1) {
                int32_t np = (int32_t)page_sel + pv;
                if (np < 1) np = (int32_t)pages;
                if (np > (int32_t)pages) np = 1;
                if ((unsigned)np != page_sel && set_selected_index(tab_node, (unsigned)np) == 1) {
                    sync_refresh_full(menu);
                    s->last_page = 0u;
                }
            } else {
                int32_t nr = (int32_t)row_sel + pv;
                if (nr < 1) nr = (int32_t)rows;
                if (nr > (int32_t)rows) nr = 1;
                if ((unsigned)nr != row_sel && set_selected_index(page_node, (unsigned)nr) == 1) {
                    sync_refresh_rows(menu);
                    s->last_row = 0u;
                }
            }
        }
        if (pok) {
            if (s->focus_col < 2) {
                s->focus_col++;
                need_redraw = 1;
            } else {
                uint32_t btn = menu + 0x9350u + (row_sel > 0u ? (row_sel - 1u) : 0u) * 0x1118u;
                s->sub_orig_val = ((get_u32_fn)FN_LABEL_GET_RESID)((void *)(btn + 0xb60u));
                s->sub_enter_ms = now;
                s->last_row = row_sel;
                s->in_sub = 1; /* Stay visible for 70ms: zero flash if popup! */
                push_key_native(s, KEY_ENTER_PRESS);
                if (tab_sel == 7u && page_sel == 1u && s->sc_row && row_sel == s->sc_row) {
                    /* 只对「屏幕校色」这一行：它的面板是原生菜单的子层，
                     * 我们必须立刻收起自己的覆盖层，否则下一次绘制/移动原生菜单会把它顶掉。
                     * 其他插件行不做任何特殊处理（保持原行为）。*/
                    s->in_sub = 2;
                    s->sub_resume_ms = 0u;
                    a7c2_set_visible(s, 0u, 0);
                }
                return;
            }
        }
           }
    }

    if (mode != s->last_mode || tab_sel != s->last_tab || page_sel != s->last_page ||
        row_sel != s->last_row || pages != s->last_pages_cnt || rows != s->last_rows_cnt ||
        pop_top != s->last_pop_top || pop_sel != s->last_pop_sel || pop_tot != s->last_pop_tot ||
        s->focus_col != s->last_focus_col) {
        if (tab_sel != s->last_tab) {
            s->page_scroll = 0;
            if (tab_sel != 7u) s->vpg = 1u;
            else s->sfx_dirty = 1u;
        }
        a7c2_sync_page_scroll(s, page_sel, pages);
        s->last_mode = mode;
        s->last_tab = tab_sel;
        s->last_page = page_sel;
        s->last_row = row_sel;
        s->last_pages_cnt = pages;
        s->last_rows_cnt = rows;
        s->last_pop_top = pop_top;
        s->last_pop_sel = pop_sel;
        s->last_pop_tot = pop_tot;
        s->last_focus_col = s->focus_col;
        need_redraw = 1;
        if (s->layer) ((unary_fn)FN_LAYER_MOVE_LAST)(s->layer);
    }

    if (s->cooldown_until && (int32_t)(now - s->cooldown_until) < 0) {
        if (need_redraw) a7c2_draw(s, mode, menu, root, tab_sel, page_sel, pages, row_sel, rows);
        return;
    }
    s->cooldown_until = 0u;

    /* ---- 触摸确认后的补刷：逼原生重建该行标签 ----
     * 触摸投合成 ENTER 后，数据层变了但原生不重建行标签，导致那一格显示不更新；
     * 硬件键会让原生重建，所以“移开选中行再移回来”应该能骗到它。*/
    if (s->mv_at_ms && (int32_t)(now - s->mv_at_ms) >= 0) {
        uint32_t mode2 = mref_mode();
        s->mv_at_ms = 0u;
        a7c2_trace_ev(s, "MV", (mode2 << 16) | (s->mv_row & 0xff));
        if (mode2 == 1u && rows >= 2u && !s->in_sub) {
            unsigned r = s->mv_row;
            if (r >= rows) r = rows - 1u;
            if (rows >= 2u) {
                unsigned other = (r + 1u < rows) ? (r + 1u) : (r - 1u);
                if (other != r) {
                    if (set_selected_index(page_node, other + 1u) == 1) sync_refresh_rows(menu);
                    if (set_selected_index(page_node, r + 1u) == 1) sync_refresh_rows(menu);
                    need_redraw = 1;
                }
            }
        } else if (mode2 == 2u) {
            push_key_native(s, KEY_ENTER_REL);
            need_redraw = 1;
        }
    }

    /* ---- 2. Always-Active Touchscreen ---- */
    short x = 32767, y = 32767;
    ((mouse_pos_fn)FN_WS_MOUSE_POS)(s->system, 0u, &x, &y);
    int state = ((mouse_state_fn)FN_WS_MOUSE_STATE)(s->system, 0u, 0u);

    if (state == 5) {
        s->last_touch_state = 5u;
        if (x >= 0 && x < 640 && y >= 0 && y < 480) {
            int hit = a7c2_hit_test((int)x, (int)y);
            if (!s->touching) {
                s->touching = 1u;
                s->touch_hit = hit;
                s->touch_cancelled = (hit == HIT_NONE) ? 1u : 0u;
                s->drag_mode = 0u;
                s->drag_x0 = (int32_t)x;
                s->drag_y0 = (int32_t)y;
                s->drag_last_y = (int32_t)y;
                s->drag_accum = 0;
                /* Instant zero-latency category switch on finger-down for Col 1 icons! */
                if (mode == 1u && hit >= HIT_TAB_BASE && hit < HIT_TAB_BASE + A7C2_MAX_TABS) {
                    unsigned tgt = RAIL_TO_TAB[hit - HIT_TAB_BASE];
                    s->touch_cancelled = 1u;
                    if (tgt <= tabs) {
                        s->focus_col = 1;
                        if (tgt != tab_sel || rd8(menu, 0x1d8u)) {
                            *(volatile uint8_t *)(menu + 0x1d8u) = 0u;
                            if (tgt == tab_sel || set_selected_index(root, tgt) == 1) {
                                sync_refresh_full(menu);
                                a7c2_hide_old_menu(s, menu, 1);
                            }
                        }
                        s->page_scroll = 0;
                        s->last_tab = 0u;
                                    return;
                    }
                }
                if (s->pressed_hit != hit) { s->pressed_hit = hit; need_redraw = 1; }
            } else if (mode == 1u && s->touch_hit >= HIT_PAGE_BASE && s->touch_hit < HIT_PAGE_BASE + A7C2_PAGE_ROWS) {
                int32_t total_dy = (int32_t)y - s->drag_y0;
                if (!s->drag_mode && (total_dy >= 12 || total_dy <= -12)) {
                    s->drag_mode = 1u; s->touch_cancelled = 1u; s->pressed_hit = HIT_NONE; need_redraw = 1;
                }
                if (s->drag_mode == 1u) {
                    int32_t step_dy = (int32_t)y - s->drag_last_y;
                    s->drag_last_y = (int32_t)y;
                    s->drag_accum += step_dy;
                    int32_t max_top = ((int32_t)pages > A7C2_PAGE_ROWS) ? ((int32_t)pages - A7C2_PAGE_ROWS) : 0;
                    while (s->drag_accum <= -26) {
                        s->drag_accum += 26;
                        if (s->page_scroll < max_top) { s->page_scroll++; need_redraw = 1; }
                    }
                    while (s->drag_accum >= 26) {
                        s->drag_accum -= 26;
                        if (s->page_scroll > 0) { s->page_scroll--; need_redraw = 1; }
                    }
                }
            } else if (mode == 2u && s->touch_hit >= HIT_ROW_BASE && s->touch_hit < HIT_ROW_BASE + A7C2_SET_ROWS) {
                int32_t total_dy = (int32_t)y - s->drag_y0;
                if (!s->drag_mode && (total_dy >= 12 || total_dy <= -12)) {
                    s->drag_mode = 2u; s->touch_cancelled = 1u; s->pressed_hit = HIT_NONE; need_redraw = 1;
                }
                if (s->drag_mode == 2u) {
                    void (*popup_up)(uint32_t) = (void *)MT_POPUP_UP;
                    void (*popup_down)(uint32_t) = (void *)MT_POPUP_DOWN;
                    int32_t step_dy = (int32_t)y - s->drag_last_y;
                    s->drag_last_y = (int32_t)y;
                    s->drag_accum += step_dy;
                    while (s->drag_accum <= -26) { s->drag_accum += 26; popup_down(menu); need_redraw = 1; }
                    while (s->drag_accum >= 26)  { s->drag_accum -= 26; popup_up(menu); need_redraw = 1; }
                    uint32_t view = find_setting_menu_view(menu);
                    if (view) *(volatile uint32_t *)(view + 0x16cu) = rd32(menu, 0x1fcu);
                }
            } else {
                int32_t dx = (int32_t)x - s->drag_x0;
                int32_t dy = (int32_t)y - s->drag_y0;
                if (dx > 20 || dx < -20 || dy > 20 || dy < -20) {
                    s->touch_cancelled = 1u;
                    if (s->pressed_hit != HIT_NONE) { s->pressed_hit = HIT_NONE; need_redraw = 1; }
                }
            }
        }
    } else if (s->touching) {
        s->last_touch_state = (uint32_t)state;
        s->drag_mode = 0u;
        int hit = s->touch_hit;
        uint32_t cancelled = s->touch_cancelled;
        s->touching = 0u;
        s->touch_hit = HIT_NONE;
        if (s->pressed_hit != HIT_NONE) { s->pressed_hit = HIT_NONE; need_redraw = 1; }

        if (!cancelled && hit != HIT_NONE) {
            if (mode == 2u) {
                uint32_t popup = menu + 0xfb20u;
                uint32_t view = find_setting_menu_view(menu);
                if (hit == HIT_BTN_CLASSIC || hit == HIT_BTN_CLOSE || hit < HIT_ROW_BASE) {
                    if (view) push_key_native(s, KEY_MENU_PRESS);
                    else ((void (*)(uint32_t))MT_POPUP_CANCEL)(menu);
                    s->cooldown_until = now + 80u;
                    return;
                } else if (hit >= HIT_ROW_BASE && hit < HIT_ROW_BASE + A7C2_SET_ROWS) {
                    unsigned r = (unsigned)(hit - HIT_ROW_BASE);
                    unsigned vis_cnt = rd8(popup, 0x6480u);
                    unsigned top = rd8(popup, 0x648cu);
                    if (r < vis_cnt && top + r < pop_tot) {
                        a7c2_confirm_popup_option(s, menu, r);
                        s->cooldown_until = now + 80u;
                        return;
                    }
                }
            } else {
                if (hit == HIT_BTN_CLASSIC) {
                    s->classic_bypass = 1;
                    a7c2_set_visible(s, 0u, 0);
                    return;
                } else if (hit == HIT_BTN_CLOSE) {
                    a7c2_set_visible(s, 0u, 0);
                    push_key_native(s, KEY_MENU_PRESS);
                    s->cooldown_until = now + 120u;
                    return;
                } else if (hit >= HIT_TAB_BASE && hit < HIT_TAB_BASE + A7C2_MAX_TABS) {
                    unsigned tgt = RAIL_TO_TAB[hit - HIT_TAB_BASE];
                    if (tgt <= tabs) {
                        s->focus_col = 1;
                        if (tgt != tab_sel || rd8(menu, 0x1d8u)) {
                            *(volatile uint8_t *)(menu + 0x1d8u) = 0u;
                            if (tgt == tab_sel || set_selected_index(root, tgt) == 1) {
                                sync_refresh_full(menu);
                                a7c2_hide_old_menu(s, menu, 1);
                            }
                        }
                        s->page_scroll = 0;
                        s->last_tab = 0u;
                                    return;
                    }
                } else if (hit >= HIT_PAGE_BASE && hit < HIT_PAGE_BASE + A7C2_PAGE_ROWS) {
                    int pidx = s->page_scroll + (hit - HIT_PAGE_BASE);
                    if (tab_sel == 7u) {
                        /* 插件页：1 插件 / 2 快门音 / 3 对焦包围 */
                        if (pidx >= 0 && pidx < 3) {
                            s->vpg = VPG_PAGES[pidx];
                            s->ui_sel = 0u;
                            s->focus_col = 2;      /* 点页签后焦点落到内容列，按键直接可用 */
                            if (s->vpg == 2u) sfx_refresh(s);
                            s->last_mode = 0u;
                            s->cooldown_until = now + 80u;
                            a7c2_draw(s, mode, menu, root, tab_sel, page_sel, pages, row_sel, rows);
                        }
                        return;
                    }
                    if (pidx >= 0 && (uint32_t)pidx < pages) {
                        s->focus_col = 2;
                        unsigned tgt_p = (unsigned)pidx + 1u;
                        if (tgt_p != page_sel) {
                            if (set_selected_index(tab_node, tgt_p) == 1) {
                                sync_refresh_full(menu);
                                a7c2_hide_old_menu(s, menu, 1);
                                s->last_page = 0u;
                            }
                        } else {
                            need_redraw = 1;
                        }
                    }
                } else if (hit >= HIT_ROW_BASE && hit < HIT_ROW_BASE + A7C2_SET_ROWS) {
                    unsigned r = (unsigned)(hit - HIT_ROW_BASE);
                    /* ---- 插件页：2/3 页全本地处理；第 1 页只有我们自己的行需拦 ---- */
                    if (tab_sel == 7u) {
                        uint32_t pg = s->vpg;
                        if (pg == 2u) {
                            if (r == 0u) sfx_toggle();
                            else if (r == 1u) { sfx_cycle(); sfx_reload_now(); }
                            else if (r == 2u) { int v = sfx_get_vol(); sfx_set_vol(v >= 2 ? 0 : v + 1); }
                            else if (r == 3u) s->vpg = 1u;
                            sfx_refresh(s);
                            s->last_mode = 0u;
                            need_redraw = 1;
                            s->cooldown_until = now + 80u;
                            a7c2_draw(s, mode, menu, root, tab_sel, page_sel, pages, row_sel, rows);
                            return;
                        }
                        if (pg == 3u) {
                            a7c2_trace_ev(s, "BT3ROW", r);
                            if (r == 0u) { s->bkt_n = bk_next_n(s->bkt_n); }
                            else if (r == 1u) { s->bkt_step++; if (s->bkt_step > 7u) s->bkt_step = 1u; }
                            else if (r == 2u) {
                                if (s->bkt_wait >= 2500u) s->bkt_wait = 800u;
                                else if (s->bkt_wait == 800u) s->bkt_wait = 1200u;
                                else if (s->bkt_wait == 1200u) s->bkt_wait = 1500u;
                                else if (s->bkt_wait == 1500u) s->bkt_wait = 2000u;
                                else s->bkt_wait = 2500u;
                            } else if (r == 3u) {
                                if (s->bkt_delay >= 8000u) s->bkt_delay = 3000u;
                                else if (s->bkt_delay == 3000u) s->bkt_delay = 5000u;
                                else s->bkt_delay = 8000u;
                            } else if (r == 4u) {
                                /* 触摸走不通时最稳的办法：模拟一次"选中第5行 + 按下 OK"，
                                 * 复用按键那条已经验证可用的执行路径。*/
                                a7c2_trace_ev(s, "BTKTOUCH", now);
                                s->ui_sel = 4u;
                                s->focus_col = 2;
                                s->pending_ok = 1u;
                                return;
                            } else if (r == 5u) s->vpg = 1u;
                            s->last_mode = 0u;
                            need_redraw = 1;
                            s->cooldown_until = now + 80u;
                            a7c2_draw(s, mode, menu, root, tab_sel, page_sel, pages, row_sel, rows);
                            return;
                        }
                        if (pg == 4u) {
                            if (r == 0u) hr_apply_4k(hr_state_4k() != 1);
                            else if (r == 1u) hr_apply_hd(hr_state_hd() != 1);
                            else if (r == 2u) s->vpg = 1u;
                            s->last_mode = 0u;
                            need_redraw = 1;
                            s->cooldown_until = now + 80u;
                            a7c2_draw(s, mode, menu, root, tab_sel, page_sel, pages, row_sel, rows);
                            return;
                        }
                        if (r >= rows) { need_redraw = 1; return; }   /* 第 1 页：不碰不存在的行 */
                    }
                    /* （已删）曾在 tab7 第 1 页把 r==5 当“返回第1页”吃掉 → 第 6 行触摸失灵
                     * （4K超采、遮罩选项都中过招）。第 1 页的 6 行都应正常进原生行处理。 */
                    if (tab_sel == 7u) {
                        if (r >= rows) { need_redraw = 1; return; }
                    }
                    s->focus_col = 2;
                    if (r + 1u != row_sel) {
                        if (set_selected_index(page_node, r + 1u) == 1) sync_refresh_rows(menu);
                    }
                    uint32_t btn = menu + 0x9350u + r * 0x1118u;
                    s->sub_orig_val = ((get_u32_fn)FN_LABEL_GET_RESID)((void *)(btn + 0xb60u));
                    s->sub_enter_ms = now;
                    s->last_row = r + 1u;
                    s->mv_row = r;
                    s->mv_at_ms = (mref_mode() ? (now + 600u) : 0u);   /* 触摸确认后补一次刷 */
                    s->in_sub = 1; /* Stay visible for 70ms: zero flash if popup! */
                    push_key_native(s, KEY_ENTER_PRESS);
                    if (tab_sel == 7u && page_sel == 1u && s->sc_row && (r + 1u) == s->sc_row) {
                        /* 屏幕校色这一行：让出屏幕，把面板交给它（实测唯一稳定的做法）*/
                        s->in_sub = 2;
                        s->sub_resume_ms = 0u;
                        a7c2_set_visible(s, 0u, 0);
                    }
                    return;
                }
            }
        }
    } else {
        s->last_touch_state = (uint32_t)state;
    }

    if (need_redraw) {
        a7c2_draw(s, mode, menu, root, tab_sel, page_sel, pages, row_sel, rows);
    }
}

static void a7c2_destroy_layer(void *sys, uint32_t id) {
    if (!sys || !id) return;
    if (((create_layer_fn)FN_WS_GET_LAYER)(sys, (const uint32_t *)&id)) {
        ((create_layer_fn)FN_WS_DESTROY_LAYER)(sys, (const uint32_t *)&id);
    }
}

static void a7c2_teardown(volatile struct a7c2_state *s) {
    if (!s->attached) return;
    a7c2_hide_old_menu(s, 0u, 0);
    a7c2_set_vis_flag(0);
    if (s->layer) ((bool_fn)FN_LAYER_SET_ACTIVE)(s->layer, 0);
    if (s->ticker_layer) ((bool_fn)FN_LAYER_SET_ACTIVE)(s->ticker_layer, 0);
    if (s->pb_layer) ((bool_fn)FN_LAYER_SET_ACTIVE)(s->pb_layer, 0);
    ((bool_fn)FN_WGT_SET_ANIMATE)((void *)s->ticker_buf, 0);
    for (int i = A7C2_NUM_LABELS - 1; i >= 0; i--) {
        ((unary_fn)FN_LABEL_DTOR)((void *)s->labels[i]);
    }
    for (int i = A7C2_NUM_PANELS - 1; i >= 0; i--) {
        ((unary_fn)FN_PANEL_DTOR)((void *)s->panels[i]);
    }
    for (int i = 11; i >= 0; i--) {
        ((unary_fn)FN_PANEL_DTOR)((void *)s->pb_panels[i]);
    }
    if (s->orig_ticker_vptr) *(uintptr_t **)s->ticker_buf = (uintptr_t *)s->orig_ticker_vptr;
    ((unary_fn)FN_WIDGET_DTOR)((void *)s->ticker_buf);
    a7c2_destroy_layer(s->system, s->layer_id);
    a7c2_destroy_layer(s->system, s->ticker_layer_id);
    a7c2_destroy_layer(s->system, s->pb_layer_id);
    s->attached = 0;
    s->visible = 0;
    s->layer = 0;
    s->ticker_layer = 0;
    s->pb_layer = 0;
}

int a7c2_life(int on) {
    volatile struct a7c2_state *s = A7C2_STATE;
    if (!on) {
        if (s->magic == A7C2_MAGIC) {
            a7c2_teardown(s);
            s->magic = 0u;
        }
        return 0;
    }

    if (s->magic == A7C2_MAGIC && s->attached) return 0;

    a7c2_memset((void *)s, 0, sizeof(*s));
    void *sys = ((ws_inst_fn)FN_WS_GET_INSTANCE)();
    if ((uintptr_t)sys < 0x10000u) return -1;

    s->system = sys;
    s->tid = current_tid();
    s->focus_col = 1;
    s->pressed_hit = HIT_NONE;
    s->touch_hit = HIT_NONE;
    s->sfx_dirty = 1u;
    s->vpg = 1u;
    s->bkt_n = 15u;
    s->bkt_step = 2u;
    s->bkt_wait = 1500u;
    s->bkt_delay = 5000u;

    s->layer_id = ((id_fn)FN_ID_GEN)("A7C2_MENU_UI_V4");
    a7c2_destroy_layer(sys, s->layer_id);
    s->layer = ((create_layer_fn)FN_WS_CREATE_LAYER)(sys, (const uint32_t *)&s->layer_id);
    if (!s->layer) return -2;
    ((bool_fn)FN_LAYER_SET_ACTIVE)(s->layer, 0);
    ((bool_fn)FN_LAYER_SET_CLEAR)(s->layer, 1);

    for (int i = 0; i < A7C2_NUM_PANELS; i++) {
        init_panel((void *)s->panels[i], s->layer_id);
    }

    for (int i = 0; i < A7C2_NUM_LABELS; i++) {
        uint32_t ha = HALIGN_LEFT;
        if (i == LBL_TOP_CNT || (i >= LBL_ROW_VAL0 && i < LBL_ROW_VAL0 + A7C2_SET_ROWS)) {
            ha = HALIGN_RIGHT;
        } else if (i == LBL_BOT_CLASSIC || i == LBL_BOT_CLOSE ||
                   (i >= LBL_PNUM0 && i < LBL_PNUM0 + A7C2_PAGE_ROWS)) {
            ha = HALIGN_CENTER;
        }
        init_label((void *)s->labels[i], s->layer_id, ha);
    }

    a7c2_memset((void *)s->ticker_buf, 0, A7C2_PANEL_BYTES);
    ((ctor_fn)FN_WIDGET_CTOR)((void *)s->ticker_buf);
    uintptr_t *orig_vt = *(uintptr_t *const *)s->ticker_buf;
    if (!orig_vt || orig_vt[32] != (uintptr_t)FN_WGT_ON_ANIMATE) return -3;
    s->orig_ticker_vptr = (uintptr_t)orig_vt;
    a7c2_memcpy((void *)s->vtable, orig_vt - 2, sizeof(s->vtable));
    s->vtable[34] = (uintptr_t)a7c2_tick;
    *(uintptr_t **)s->ticker_buf = (uintptr_t *)s->vtable + 2;

    s->ticker_layer_id = ((id_fn)FN_ID_GEN)("A7C2_MENU_TICK_V4");
    a7c2_destroy_layer(sys, s->ticker_layer_id);
    s->ticker_layer = ((create_layer_fn)FN_WS_CREATE_LAYER)(sys, (const uint32_t *)&s->ticker_layer_id);
    if (!s->ticker_layer) return -4;
    ((bool_fn)FN_LAYER_SET_CLEAR)(s->ticker_layer, 0);
    ((layer_id_fn)FN_WIDGET_SET_LAYER)((void *)s->ticker_buf, (const uint32_t *)&s->ticker_layer_id);
    ((bool_fn)FN_LAYER_SET_ACTIVE)(s->ticker_layer, 1);

    s->pb_layer_id = ((id_fn)FN_ID_GEN)("A7C2_PB_MASK_V1");
    a7c2_destroy_layer(sys, s->pb_layer_id);
    s->pb_layer = ((create_layer_fn)FN_WS_CREATE_LAYER)(sys, (const uint32_t *)&s->pb_layer_id);
    if (s->pb_layer) {
        ((bool_fn)FN_LAYER_SET_ACTIVE)(s->pb_layer, 0);
        ((bool_fn)FN_LAYER_SET_CLEAR)(s->pb_layer, 0);
        ((unary_fn)FN_LAYER_MOVE_LAST)(s->pb_layer);  /* 仅创建时置顶一次，之后不再 moveLast */
        for (int i = 0; i < 12; i++) {
            init_panel((void *)s->pb_panels[i], s->pb_layer_id);
        }
    }
    s->pb_ov_on = 0u;
    s->pb_ov_hash = 0u;

    s->attached = 1;
    s->magic = A7C2_MAGIC;
    ((bool_fn)FN_WGT_SET_ANIMATE)((void *)s->ticker_buf, 1);
    return 0;
}
