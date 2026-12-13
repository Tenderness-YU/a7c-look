/* my_menu.h — R4「我的菜单强化」核心模块（双栏选择器数据侧 + 自绘 UI）
 * 工程: a7c-menu-overlay（A7C 一代 2.03, mlv2 .mod 叠层）—— 批2 R4
 * 设计参照: a7c2-menu-reference/pages/217（添加项目：选择项目 双栏选择器）、
 *           277（添加项目：选择位置）、18（从我的菜单显示 开关弹窗）、17（我的菜单设置语境）
 *           ——仅借设计与自绘代码；A7C II 二进制/地址/图形资源一律不平移。
 *
 * ★ 构建约束（freestanding 三条构建线共用；mod 线 -DOV_MOD_BUILD -ffreestanding -nostdlib）：
 *   本模块 .c/.h 内【禁止】stdio/FILE/printf/malloc/clock_gettime/系统调用/文件 IO：
 *   ① 性能计时一律走 now_ms 入参（调用方传时间戳，模块只做差值记账，见 my_menu_render_timed）；
 *   ② mm_persist() 为纯内存桩 + 函数指针钩子（宿主侧由 tools/preview_r4.c 注入文件写实现；
 *      实机走【原厂设置存储】通道落盘，不自造格式、不自建文件系统布局）；
 *   ③ my_menu_stats() 的内存数字为模块自记账（静态/常量数据规模），进程 VmHWM 由宿主侧量测。
 *   数据表（54 页候选条目）为 const 静态数据（见 my_menu.c g_mm_candidates），零运行时分配。
 */
#ifndef MY_MENU_H
#define MY_MENU_H

#include <stdint.h>
#include <stddef.h>

/* ---- 布局常量（640x480；PIL 量测定标于 evidence/host-preview-r4/meas/，对照见 docs/走查表-R4.md） ---- */
#define MM_FB_W 640
#define MM_FB_H 480

#define MM_CAT_COUNT        7      /* 左栏 7 分类（217 实测） */
#define MM_ROWS_PER_PAGE    7      /* 右栏 7 行/页（217 实测 y46..417, 53px 行距） */
#define MM_PAGE_COUNT       54     /* 选择器 1..54（217 页码「1/54」） */
#define MM_CANDIDATE_COUNT  (MM_ROWS_PER_PAGE * MM_PAGE_COUNT)  /* 378 */
#define MM_TAB_COUNT        2      /* 双页签：我的菜单 / 我的菜单 2 */
#define MM_SLOT_COUNT       6      /* 每页签 6 个位置（277「我的菜单1..6」） */
#define MM_EV_STR           64

/* 选择器/位置页几何（217/277 实测） */
#define MM_PICK_TOP        46      /* 顶栏高（#444444，y0..45） */
#define MM_PANEL_BOT       423     /* 面板底（y424 起黑） */
#define MM_ROW_PITCH       53      /* 行距（左右栏同） */
#define MM_SPLIT_X         370     /* 双栏分割 x（左 #111111 / 右 #222222） */
#define MM_TILE_X          0
#define MM_TILE_W          48      /* 图标块（实测 x0..48 边界，取 48） */
#define MM_BADGE_X         63      /* 编号徽记 26x26（实测 27x27 @x63..89） */
#define MM_BADGE_YOFF      13
#define MM_CAT_NAME_X      104
#define MM_ROW_ICON_X      382     /* 右栏条目小图标槽 18px */
#define MM_ROW_NAME_X      386     /* 无图标条目名 x */
#define MM_ROW_NAME_X_IC   406     /* 带图标条目名 x */
#define MM_SELBAR_X        374     /* 右栏选中橙条 x374..635（262x49 内缩条） */
#define MM_SELBAR_W        262
#define MM_SELBAR_H        49
#define MM_SELBAR_YOFF     3
#define MM_CHEV_Y          426     /* ▼ 中心 y（实测墨迹 y421..430） */
#define MM_CHEV_L_X        231     /* 左 ▼（实测 x223..240） */
#define MM_CHEV_R_X        504     /* 右 ▼（实测 x496..513） */
#define MM_BOT_Y           427     /* 底栏顶（黑） */

/* 我的菜单页（17 语境）几何 */
#define MM_L_TOP_H         43      /* 顶栏高（黑，y0..42） */
#define MM_L_SIDE_TILE     48      /* 侧栏 8 块 48x48，y=43+48k */
#define MM_L_SUBTAB_X      48
#define MM_L_SUBTAB_W      87      /* 子页签列 x48..135（名在 134 硬裁剪） */
#define MM_L_SEP_X         134     /* 分隔线 x134..135 #333333 */
#define MM_L_LIST_X        136     /* 列表区 x136..639 */
#define MM_L_SELBAR_X      138     /* 选中行满行橙条 x138..635 */
#define MM_L_SELBAR_W      498

/* 18 弹窗几何（选项行距 51px：radio 中心 y118.5/169 实测 Δ50.5 取 51；
 * 与 docs/几何对照-R3R4.md 的 50px 口径差 1px，本模块以实测为准并注明） */
#define MM_DLG_X           64
#define MM_DLG_Y           9
#define MM_DLG_W           514     /* x64..577 */
#define MM_DLG_H           462     /* y9..470 */
#define MM_DLG_TITLE_H     63      /* 标题黑区 y10..72 */
#define MM_DLG_BODY_Y      73      /* 面板 #333333 y73..403 */
#define MM_DLG_BODY_BOT    403
#define MM_DLG_ROW0_Y      94      /* 选项行 1 顶 */
#define MM_DLG_ROW_PITCH   51
#define MM_DLG_ROW_H       49
#define MM_DLG_ROW_X       82      /* 选中条 x82..554 */
#define MM_DLG_ROW_W       473
#define MM_DLG_RADIO_X     91      /* 圆钮 x91..113（Ø23） */
#define MM_DLG_RADIO_CY    25      /* 相对行顶 */
#define MM_DLG_OPT_X       126     /* 选项文字 x */
#define MM_DLG_BTN_Y       410     /* 按钮区 y410..463 */
#define MM_DLG_BTN1_X      399     /* 🗑? 按钮 x399..471 */
#define MM_DLG_BTN1_W      73
#define MM_DLG_BTN2_X      488     /* MENU 返回按钮 x488..566 */
#define MM_DLG_BTN2_W      79

/* ---- 候选条目（54 页全量数据；来源拆分见 evidence/host-preview-r4/meas/mm_table_stats.txt） ----
 * 全部为「设计转录」：217/277/18/17 参照屏文字名 + menu-tree.json 文字名（OCR 最小清洗）
 * + 批1 src/menu_data.h A7C 菜单条目补足。icon: 0=无 1=相机 2=录影（参照 217「文件格式」双态形态）。 */
typedef struct {
    const char *name;
    uint8_t cat;          /* 0..6 对应 g_mm_cat_names */
    uint8_t icon;
    uint8_t transcribed;  /* 1=设计转录 0=变体补位 */
} mm_candidate_t;

extern const mm_candidate_t g_mm_candidates[MM_CANDIDATE_COUNT];
extern const char *const g_mm_cat_names[MM_CAT_COUNT];

/* ---- 我的菜单槽（添加/删除/排序后的集合） ---- */
typedef struct {
    const char *name;
    uint8_t icon;
    uint8_t used;
} mm_slot_t;

/* ---- 模式 ---- */
typedef enum {
    MM_MODE_LIST = 0,      /* 我的菜单列表页（双页签） */
    MM_MODE_ADD_PICKER,    /* 添加项目：选择项目（双栏选择器，1..54） */
    MM_MODE_POSITION,      /* 添加项目：选择位置（我的菜单1..6） */
    MM_MODE_SETTINGS       /* 从我的菜单显示 开关弹窗 */
} mm_mode_t;

/* ---- 状态 ---- */
typedef struct {
    int tab;                     /* 0=我的菜单 1=我的菜单 2（双页签） */
    mm_mode_t mode;
    int page;                    /* 选择器页码 1..54 */
    int cat;                     /* 左栏分类选中 0..6 */
    int row;                     /* 右栏行选中 0..6 */
    int list_sel;                /* LIST 模式行选中 0..6 */
    int list_page;               /* LIST 槽位屏 0=槽1..4 / 1=槽5..6（7 行可视区口径） */
    int pos_sel;                 /* POSITION 目标位置 1..6（277 页码「k/6」） */
    int pending;                 /* 待放置/排序的槽下标 0..5，-1=无 */
    mm_slot_t items[MM_TAB_COUNT][MM_SLOT_COUNT];
    int item_count[MM_TAB_COUNT];
    int show_from_my_menu;       /* 「从我的菜单显示」开关（18 弹窗） */
    int settings_focus;          /* SETTINGS 弹窗焦点 0=开 1=关 */
    /* 事件记账（走查证据） */
    unsigned ev_total;
    unsigned ev_add, ev_move, ev_toggle, ev_page_turn, ev_cat_switch,
             ev_row_select, ev_tab_switch, ev_mode_change, ev_del, ev_settings;
    char last_event[MM_EV_STR];
} my_menu_state_t;

/* ---- 命中区（R4 几何判定） ---- */
typedef enum {
    MM_ZONE_NONE = 0,
    MM_ZONE_TOPBAR,          /* 标题/页码 */
    MM_ZONE_CAT,             /* 左栏分类行 index=0..6（选择器） */
    MM_ZONE_POS,             /* 位置行 index=1..6（选择位置） */
    MM_ZONE_TAB,             /* 子页签行 index=0..1（双页签） */
    MM_ZONE_ROW,             /* 右栏条目行 index=0..6（选择器） */
    MM_ZONE_LIST_ROW,        /* 我的菜单列表行 index=0..6 */
    MM_ZONE_CHEV_L, MM_ZONE_CHEV_R,
    MM_ZONE_BOTTOM_PAGE, MM_ZONE_BOTTOM_HELP, MM_ZONE_BOTTOM_CLOSE,
    MM_ZONE_OPT,             /* 弹窗选项行 index=0开/1关 */
    MM_ZONE_DLG_BTN          /* 弹窗按钮 index=0 🗑? / 1 MENU 返回 */
} mm_zone_t;

typedef struct { mm_zone_t zone; int index; } mm_hit_t;

/* ---- 状态机 / 交互 ---- */
void my_menu_init(my_menu_state_t *s);              /* 初始 LIST 双页签态 */
void my_menu_tap(my_menu_state_t *s, int x, int y);  /* 单击命中分发 */
mm_hit_t my_menu_hit_test(const my_menu_state_t *s, int x, int y);
void my_menu_page_next(my_menu_state_t *s);          /* 选择器翻页 1→2（页码联动） */
void my_menu_page_prev(my_menu_state_t *s);
void my_menu_add(my_menu_state_t *s);                /* 取右栏当前行候选→追加→转 POSITION */
void my_menu_move(my_menu_state_t *s, int pos);      /* 排序移动/放置到位置 pos(1..6) */
void my_menu_toggle(my_menu_state_t *s);             /* 「从我的菜单显示」开关翻转 */
void my_menu_del(my_menu_state_t *s);                /* 删除选中项（底栏 🗑? 映射） */
void my_menu_set_tab(my_menu_state_t *s, int tab);   /* 双页签切换 */
void my_menu_open_picker(my_menu_state_t *s);        /* 进入 ADD_PICKER（页 1/分类 0） */
void my_menu_open_settings(my_menu_state_t *s);      /* 进入 SETTINGS 弹窗 */
void my_menu_back(my_menu_state_t *s);               /* 返回（弹窗→LIST；选择器→LIST） */

/* ---- 渲染（640x480x3 RGB888） ---- */
void my_menu_render(const my_menu_state_t *s, unsigned char *rgb);

/* ---- 性能自检（计时由调用方采样 now_ms 传入，模块只做差值记账） ----
 * 用法：t0=now_ms(); my_menu_render(s, rgb); t1=now_ms(); my_menu_perf_record(t0, t1);
 * 即渲染计时的两个时间戳均由调用方（宿主 preview / QEMU harness）采样传入。 */
typedef struct {
    unsigned calls;
    unsigned last_ms, min_ms, max_ms;
    unsigned long long total_ms;
} my_menu_perf_t;

void my_menu_perf_record(unsigned t_begin_ms, unsigned t_end_ms);
const my_menu_perf_t *my_menu_perf(void);
void my_menu_perf_reset(void);

/* ---- 统计（条目数/页数/内存占用估算；进程内存峰值由宿主侧量测） ---- */
typedef struct {
    unsigned candidate_count;    /* 378 */
    unsigned page_count;         /* 54 */
    unsigned rows_per_page;      /* 7 */
    unsigned cat_count;          /* 7 */
    unsigned items[MM_TAB_COUNT];/* 各页签已放置条目数 */
    unsigned mem_candidates;     /* g_mm_candidates 表字节 */
    unsigned mem_strings;        /* 条目名字串估算字节 */
    unsigned mem_state;          /* sizeof(my_menu_state_t) */
    unsigned mem_static_total;   /* 模块静态数据估算合计 */
} my_menu_stats_t;

void my_menu_stats(const my_menu_state_t *s, my_menu_stats_t *out);

/* ---- 数据侧节点 API 抽象（函数指针表 + mock） ----
 * 实机实现走 chanhf offsets-2.03.md（A7C 2.03 自有地址，非 A7C II 偏移）：
 *   getSRNumSelectedItem    0x17B0753D
 *   getSubItemBySRNum       0x17B074D9
 *   setItemSelectedBySRNum  0x17B07A0F   ★ B39 死路：返回 1（成功）但屏幕毫无变化——
 *        pnode 不是弹层高亮依赖的当前项；MTF2 写 menu+0x1fc 后再单独 apply。
 *        【禁止】再在 pnode 上试选中；此槽位仅留签名占位，实机侧勿接线。
 *   binding                 0x16AA090D
 *   refreshTabsAndHeader    0x16AA1251
 *   refresh(menu, 0)        0x16AA0FF9
 * 出处：work/sony-a7c-menu-touch-2.03-main/docs/offsets-2.03.md:49-54 与 KNOWN_BUGS.md:265(B39)。
 * mock 实现（mm_node_api_mock）供 QEMU/宿主离线驱动，纯内存、零系统调用。 */
typedef struct {
    int         (*getSRNumSelectedItem)(void *menu);
    const char *(*getSubItemBySRNum)(void *menu, int sr);
    int         (*setItemSelectedBySRNum)(void *menu, int sr); /* B39 死路，见上 */
    int         (*binding)(void *menu);
    void        (*refreshTabsAndHeader)(void *menu);
    void        (*refresh)(void *menu, int flags);
} mm_node_api_t;

void mm_node_bind(const mm_node_api_t *api, void *menu); /* 注入实机/mock 表与 menu 指针 */
const mm_node_api_t *mm_node_api_mock(void);

/* ---- 设置持久化桩（纯内存 + 函数指针钩子） ----
 * mm_persist() 默认不落盘（返回 0，内存内联）；宿主侧（tools/preview_r4.c）注入文件写实现
 * （预览证据 evidence/host-preview-r4/my_menu_settings.txt）。
 * 实机实现应走【原厂设置存储】通道（Sony 设置项存储机制），不自造格式。 */
typedef int (*mm_persist_fn)(void *ctx, const my_menu_state_t *s);
void mm_persist_set_hook(mm_persist_fn fn, void *ctx);
int  mm_persist(const my_menu_state_t *s);   /* 0=ok（无钩子时为空操作） */

#endif /* MY_MENU_H */
