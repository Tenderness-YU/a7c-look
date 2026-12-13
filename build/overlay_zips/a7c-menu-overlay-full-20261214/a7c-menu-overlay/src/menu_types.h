/* menu_types.h — A7C II 式菜单叠层：数据类型（R1 骨架 + R2 交互共用）
 * 工程: a7c-menu-overlay (A7C 一代 2.03, mlv2 .mod 叠层)
 * 设计参照: a7c2-menu-reference/pages/566,567,300（仅借设计，不平移资源）
 */
#ifndef MENU_TYPES_H
#define MENU_TYPES_H

#include <stdint.h>
#include <stddef.h>

#define OV_FB_W 640
#define OV_FB_H 480

/* ---- 布局常量（640x480，口径见 docs/几何对照说明.md） ---- */
#define OV_TOPBAR_H 30          /* 顶栏：面包屑 + 页码 */
#define OV_LIST_TOP 32          /* 列表/侧栏/子页签顶 */
#define OV_ROW_H 48             /* 任务书口径：48px 大条目行 */
#define OV_VISIBLE_ROWS 8       /* (432-32)/48 = 8 行 + 16px 滚动提示带 */
#define OV_BOTTOM_Y 432         /* 底部操作栏顶 */
#define OV_SIDEBAR_X 0
#define OV_SIDEBAR_W 64
#define OV_SUBTAB_X 64
#define OV_SUBTAB_W 72          /* 64..136 */
#define OV_LIST_X 136
#define OV_CHEVRON_Y 416        /* 滚动提示带 y 中心 */

/* ---- 条目类型 ---- */
enum {
    ITEM_VALUE = 0,   /* 右侧当前值（橙），单击→ENTER 派发原厂值修改路径 */
    ITEM_ARROW = 1,   /* 右侧 ▶，单击→下钻子页（导航） */
    ITEM_DISABLED = 2 /* 置灰不可用 */
};

typedef struct menu_item {
    const char *name;
    const char *value;          /* ITEM_VALUE 的右侧值；其余为 NULL */
    uint8_t kind;               /* ITEM_* */
    uint8_t has_icon;           /* 左侧小图标（参照 566/300 的标记位） */
    const struct menu_page *child; /* ITEM_ARROW 下钻目标（NULL=无子页） */
} menu_item_t;

typedef struct menu_page {
    const char *name;           /* 子页/子页签名（面包屑第二段） */
    const menu_item_t *items;
    int item_count;
} menu_page_t;

typedef struct {
    const char *sidebar_label;  /* 侧栏标签，如 "AF·MF" */
    const char *crumb_name;     /* 面包屑分类名，如 "对焦"（566 口径） */
    uint32_t accent;            /* 0xRRGGBB 亮色（RGBA4444 量化口径） */
    const menu_page_t *pages;   /* 数字子页签 = pages[0..page_count) */
    int page_count;
} menu_category_t;

/* ---- 菜单全景数据（menu_data.h 提供） ---- */
__attribute__((visibility("hidden")))
extern const menu_category_t g_menu[];
__attribute__((visibility("hidden")))
extern const int g_menu_category_count;

/* ---- 叠层状态机 ---- */
typedef struct {
    int visible;                /* 0=已关闭（交还原厂） */
    int category;               /* 0..7 侧栏 */
    int subtab;                 /* 子页签下标 */
    int cursor;                 /* 选中条目下标（页内绝对） */
    int scroll;                 /* 首个可见行下标 */
    /* 下钻子页（depth=1，v1 只支持一层） */
    int depth;
    const menu_item_t *parent_item;
    const menu_page_t *child_page;
    int child_cursor;
    int child_scroll;
    /* 事件回执（走查表证据） */
    unsigned ev_enter_dispatched;   /* 累计：ENTER 派发原厂值修改路径 */
    unsigned ev_navigate;           /* 累计：下钻/返回 */
    unsigned ev_category_switch;
    unsigned ev_subtab_switch;
    unsigned ev_row_select;
    unsigned ev_scroll_steps;
    unsigned ev_menu_close;
    unsigned ev_back;
    char last_event[64];            /* 最近一条事件文本 */
} menu_state_t;

/* ---- 动作（触控命中与按键统一入口；R2 只做导航/选中） ---- */
typedef enum {
    ACT_NONE = 0,
    ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT,
    ACT_ENTER, ACT_BACK, ACT_MENU,
    ACT_WHEEL_CW, ACT_WHEEL_CCW,
    ACT_SELECT_CATEGORY,   /* a=分类下标（侧栏点切） */
    ACT_SELECT_SUBTAB,     /* a=子页签下标（子页签点切） */
    ACT_SELECT_ROW,        /* a=可见行号 0..7（整行直选） */
    ACT_TAP,               /* a=x, b=y（单击命中分发） */
    ACT_SWIPE,             /* a=x1,b=y1,c=x2,d=y2（滑动滚动） */
    ACT_PAGE_TURN          /* 底部「页面」= 整屏翻页 */
} act_type_t;

typedef struct { act_type_t type; int a, b, c, d; } menu_action_t;

/* ---- 命中区（R2 几何判定） ---- */
typedef enum {
    ZONE_NONE = 0, ZONE_SIDEBAR, ZONE_SUBTAB, ZONE_LIST,
    ZONE_TOPBAR, ZONE_BOTTOM_PAGE, ZONE_BOTTOM_HELP, ZONE_BOTTOM_CLOSE
} hit_zone_t;

typedef struct { hit_zone_t zone; int index; } hit_result_t;

void menu_state_init(menu_state_t *s);
void menu_apply(menu_state_t *s, const menu_action_t *act);
hit_result_t menu_hit_test(const menu_state_t *s, int x, int y);
const menu_page_t *menu_current_page(const menu_state_t *s);
int menu_page_first_visible(const menu_state_t *s);   /* scroll */
int menu_page_cursor(const menu_state_t *s);
void menu_page_screen_index(const menu_state_t *s, int *num, int *den); /* 页码 n/m */

#endif /* MENU_TYPES_H */
