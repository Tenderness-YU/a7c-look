#ifndef A7C_LOOK_MENU_H
#define A7C_LOOK_MENU_H

/* Pure control/state logic for the on-camera look picker. No camera symbols. */

#define LOOK_COUNT 18
#define LOOK_VISIBLE 6          /* rows per page */

/* 版式取自 waisiwei17/sony-a7c-open-plugin 的 look_picker.c（A7C 2.00 实测值）：
 *   面板 place_panel(RAIL, 396, 14, 232, 452)  → x 396..628, y 14..466
 *   页签 tx[]={408,479,550}, y=56, w=66, h=28
 *   列表 y = 100 + r*47, 行高 42, x 408..616
 *   强度行 y 348..392（减号 408..440, 加号 584..616）
 *   底部按钮 y 404..444
 * 那边只有 A/B 和 Done 两个键（各 100 宽），我们三个键均分 408..620。 */
/* 2026-12-06：整块面板从右侧搬到左侧。原来 x 396..628，现在 8..240。
 * 所有 X 常量都由 PANEL_DX 推出来，以后要挪整块只改这一个数。 */
/* 2026-12-07：改成运行时变量 —— 屏幕翻转时整块面板要跟着换边。
 * 所有 X 常量都是「基准 + g_panel_dx」，在 place()/比较里运行时求值，
 * 所以只改这一个变量，整块面板就整体平移。 */
extern int g_panel_dx;
#define PANEL_DX (g_panel_dx)

#define PANEL_X0 (396 + PANEL_DX)     /* 8  */
#define PANEL_Y0 14
#define PANEL_W  232
#define PANEL_H  452

#define TAB_X0 (408 + PANEL_DX)       /* 20 */
#define TAB_W  66
#define TAB_GAP 5
#define TAB_Y0 56
#define TAB_H  28

#define STRIP_X0 (408 + PANEL_DX)     /* 20 */
#define STRIP_X1 (616 + PANEL_DX)     /* 228 */
#define STRIP_Y0 100
#define STRIP_STEP 40
#define STRIP_CELL_H 36

#define SLD_Y0 348
#define SLD_Y1 392
#define SLD_MINUS_X0 (404 + PANEL_DX) /* 16 */
#define SLD_MINUS_X1 (448 + PANEL_DX) /* 60 */
/* 加号热区：原来 576..622，但屏幕最右约 20 px 是触摸死区（620+），
 * 实际可用只剩 44 px，手指很难点中。整体左移到 544..616，热区 72 px。 */
#define SLD_PLUS_X0 (544 + PANEL_DX)  /* 156 */
#define SLD_PLUS_X1 (616 + PANEL_DX)  /* 228 */

#define BTN_PREV_X0 (408 + PANEL_DX)  /* 20 */
#define BTN_PREV_X1 (476 + PANEL_DX)  /* 88 */
#define BTN_PREV_Y0 404
#define BTN_PREV_Y1 444
#define BTN_NEXT_X0 (480 + PANEL_DX)  /* 92 */
#define BTN_NEXT_X1 (548 + PANEL_DX)  /* 160 */
#define BTN_NEXT_Y0 404
#define BTN_NEXT_Y1 444
#define BTN_EXIT_X0 (552 + PANEL_DX)  /* 164 */
#define BTN_EXIT_X1 (620 + PANEL_DX)  /* 232 */
#define BTN_EXIT_Y0 404
#define BTN_EXIT_Y1 444

/* 保留给滚动条/旧代码引用（新版式不用） */
#define BAR_X0 (620 + PANEL_DX)
#define BAR_X1 (626 + PANEL_DX)
#define BAR_Y0 100
#define BAR_Y1 335

struct look_menu {
    int visible, page;
    int sel;                      /* 0 = look off, 1..18 = kernel slot */
    int last;                     /* last non-zero sel, for the toggle */
    int selected;                 /* row highlighted under the finger, -1 none */
    int touch_ready, touching;
    int btn;                      /* 0 none, 1 prev, 2 next, 3 exit */
    unsigned last_sample, hold_started;
    int have_sample, released, pending, fired;
};

enum look_change {
    LOOK_REDRAW = 1,
    LOOK_OPENED = 2,
    LOOK_CLOSED = 4,
    LOOK_APPLIED = 8
};

void look_menu_init(struct look_menu *m);
const char *look_name(int index);      /* index 0..17 -> display name */
unsigned look_menu_hold(struct look_menu *m, unsigned now_ms, int pressed);
int look_menu_top(const struct look_menu *m);
int look_menu_page_count(void);
int look_menu_index_at(int top, int x, int y);
unsigned look_menu_pick(struct look_menu *m, int index);
unsigned look_menu_touch(struct look_menu *m, int down, int x, int y);
unsigned look_menu_close(struct look_menu *m);

#endif
