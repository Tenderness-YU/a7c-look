/* menu_model.c — 仿 A7C II 菜单叠层：导航/选中状态机 + 触控命中测试
 * R2 口径：叠层只负责导航与选中；键值修改沿用原厂路径（ENTER 派发，不改参数语义）。
 * 交互红线（chanhf KNOWN_BUGS 摘要）：
 *   - 单击命中只做几何判定，不碰原生控件方法（B22）
 *   - 行=整行命中带（48px），坐标过滤 0x7FFF 无效哨兵（B27）
 *   - 单击一次 = 移动 + ENTER 派发（B46/B64：只选中不提交=屏幕无反应）
 *   - 滑动阈值 56px（B66：菜单页内滑动）；长列表自绘滚动不受 B22 限制
 */
#include "menu_types.h"

#include <string.h>

static void note(menu_state_t *s, const char *ev)
{
    unsigned i = 0;
    while (ev[i] && i < sizeof s->last_event - 1) { s->last_event[i] = ev[i]; ++i; }
    s->last_event[i] = 0;
}

void menu_state_init(menu_state_t *s)
{
    memset(s, 0, sizeof *s);
    s->visible = 1;
    s->category = 4;               /* 上电落在 AF·MF/对焦（566 参照态） */
    s->subtab = 0;
    s->cursor = 0;
    s->scroll = 0;
}

const menu_page_t *menu_current_page(const menu_state_t *s)
{
    const menu_category_t *cat;
    if (s->depth && s->child_page) return s->child_page;
    cat = &g_menu[s->category];
    return &cat->pages[s->subtab];
}

int menu_page_first_visible(const menu_state_t *s) { return s->depth ? s->child_scroll : s->scroll; }
int menu_page_cursor(const menu_state_t *s) { return s->depth ? s->child_cursor : s->cursor; }

/* 页码 n/m：光标所在屏（分类内第 n 屏）/ 分类总 m 屏（语义口径见 docs/几何对照说明.md） */
void menu_page_screen_index(const menu_state_t *s, int *num, int *den)
{
    const menu_category_t *cat = &g_menu[s->category];
    int i, before = 0, total = 0, per = OV_VISIBLE_ROWS;
    int cursor = s->depth ? s->child_cursor : s->cursor;
    if (s->depth) { *num = 1; *den = 1; return; }
    for (i = 0; i < cat->page_count; ++i) {
        int screens = (cat->pages[i].item_count + per - 1) / per;
        if (screens < 1) screens = 1;
        if (i < s->subtab) before += screens;
        total += screens;
    }
    *num = before + cursor / per + 1;
    *den = total;
}

static void clamp_view(menu_state_t *s, int *cursor, int *scroll, int count)
{
    (void)s;
    if (count <= 0) { *cursor = 0; *scroll = 0; return; }
    if (*cursor >= count) *cursor = count - 1;
    if (*cursor < 0) *cursor = 0;
    if (*cursor < *scroll) *scroll = *cursor;
    if (*cursor >= *scroll + OV_VISIBLE_ROWS) *scroll = *cursor - OV_VISIBLE_ROWS + 1;
    if (*scroll > count - 1) *scroll = count - 1;
    if (*scroll < 0) *scroll = 0;
}

static void move_cursor(menu_state_t *s, int delta)
{
    if (s->depth) {
        s->child_cursor += delta;
        clamp_view(s, &s->child_cursor, &s->child_scroll, s->child_page->item_count);
    } else {
        const menu_page_t *pg = menu_current_page(s);
        s->cursor += delta;
        clamp_view(s, &s->cursor, &s->scroll, pg->item_count);
    }
}

static void scroll_by(menu_state_t *s, int delta)
{
    /* 长列表滑动滚动：只动视口，光标跟随夹取（口径见走查表） */
    int *scroll = s->depth ? &s->child_scroll : &s->scroll;
    int *cursor = s->depth ? &s->child_cursor : &s->cursor;
    const menu_page_t *pg = menu_current_page(s);
    int count = pg->item_count;
    if (count <= 0) return;
    *scroll += delta;
    if (*scroll > count - OV_VISIBLE_ROWS) *scroll = count - OV_VISIBLE_ROWS;
    if (*scroll < 0) *scroll = 0;
    if (*scroll > count - 1) *scroll = count - 1;
    if (*cursor < *scroll) *cursor = *scroll;
    if (*cursor >= *scroll + OV_VISIBLE_ROWS) *cursor = *scroll + OV_VISIBLE_ROWS - 1;
    if (*cursor >= count) *cursor = count - 1;
    s->ev_scroll_steps += (unsigned)(delta < 0 ? -delta : delta);
}

static void enter_item(menu_state_t *s)
{
    const menu_page_t *pg = menu_current_page(s);
    int cursor = s->depth ? s->child_cursor : s->cursor;
    const menu_item_t *it;
    if (pg->item_count <= 0) return;
    it = &pg->items[cursor];
    if (it->kind == ITEM_DISABLED) { note(s, "disabled item: enter ignored"); return; }
    if (it->kind == ITEM_ARROW) {
        if (it->child && !s->depth) {
            s->depth = 1;
            s->parent_item = it;
            s->child_page = it->child;
            s->child_cursor = 0;
            s->child_scroll = 0;
            s->ev_navigate++;
            note(s, "navigate: drill into child page");
        } else {
            /* 无子页目标：原厂路径（确认框/选择器属 R4/R6，未接管） */
            s->ev_enter_dispatched++;
            note(s, "arrow w/o child: dispatch to stock path (R4/R6)");
        }
        return;
    }
    /* ITEM_VALUE：ENTER 派发原厂值修改路径（B40 差值单键合成在 .mod 后端） */
    s->ev_enter_dispatched++;
    note(s, "enter: dispatch ENTER to stock value path");
}

static void go_back(menu_state_t *s)
{
    if (s->depth) {
        s->depth = 0;
        s->child_page = NULL;
        s->parent_item = NULL;
        s->ev_navigate++;
        note(s, "back: return to parent list");
        return;
    }
    s->ev_back++;
    note(s, "back: at root (close via MENU)");
}

static void select_category(menu_state_t *s, int idx)
{
    if (idx < 0 || idx >= g_menu_category_count) return;
    if (idx == s->category) return;
    s->category = idx;
    s->subtab = 0;
    s->cursor = 0;
    s->scroll = 0;
    s->depth = 0;
    s->child_page = NULL;
    s->ev_category_switch++;
    note(s, "sidebar: category switched");
}

static void select_subtab(menu_state_t *s, int idx)
{
    const menu_category_t *cat = &g_menu[s->category];
    if (s->depth) return;
    if (idx < 0 || idx >= cat->page_count) return;
    if (idx == s->subtab) return;
    s->subtab = idx;
    s->cursor = 0;
    s->scroll = 0;
    s->ev_subtab_switch++;
    note(s, "subtab: page switched");
}

static void select_row(menu_state_t *s, int visible_row)
{
    int *scroll = s->depth ? &s->child_scroll : &s->scroll;
    int *cursor = s->depth ? &s->child_cursor : &s->cursor;
    const menu_page_t *pg = menu_current_page(s);
    int target;
    if (visible_row < 0 || visible_row >= OV_VISIBLE_ROWS) return;
    target = *scroll + visible_row;
    if (target >= pg->item_count) return;
    *cursor = target;
    s->ev_row_select++;
    note(s, "row: whole-row direct select");
}

hit_result_t menu_hit_test(const menu_state_t *s, int x, int y)
{
    hit_result_t r = {ZONE_NONE, -1};
    if (x < 0 || x >= OV_FB_W || y < 0 || y >= OV_FB_H) return r;
    if (x == 0x7FFF || y == 0x7FFF) return r;          /* B27 无效哨兵 */
    if (y < OV_TOPBAR_H) { r.zone = ZONE_TOPBAR; return r; }
    if (y >= OV_BOTTOM_Y) {
        if (x >= 260 && x < 380) r.zone = ZONE_BOTTOM_PAGE;
        else if (x >= 380 && x < 520) r.zone = ZONE_BOTTOM_HELP;
        else if (x >= 520) r.zone = ZONE_BOTTOM_CLOSE;
        return r;
    }
    if (y < OV_LIST_TOP) return r;
    if (x < OV_SIDEBAR_W) {
        r.zone = ZONE_SIDEBAR;
        r.index = (y - OV_LIST_TOP) / OV_ROW_H;
        if (r.index >= g_menu_category_count) r.index = -1;
        return r;
    }
    if (x < OV_LIST_X) {
        r.zone = ZONE_SUBTAB;
        r.index = (y - OV_LIST_TOP) / OV_ROW_H;
        if (r.index >= g_menu[s->category].page_count) r.index = -1;
        return r;
    }
    {
        int row = (y - OV_LIST_TOP) / OV_ROW_H;
        const menu_page_t *pg = menu_current_page(s);
        int scroll = s->depth ? s->child_scroll : s->scroll;
        if (row < OV_VISIBLE_ROWS && scroll + row < pg->item_count) {
            r.zone = ZONE_LIST;
            r.index = row;
        }
        return r;
    }
}

void menu_apply(menu_state_t *s, const menu_action_t *act)
{
    if (!s->visible && act->type != ACT_MENU) return;
    switch (act->type) {
    case ACT_UP:    move_cursor(s, -1); break;
    case ACT_DOWN:  move_cursor(s, +1); break;
    case ACT_WHEEL_CW:  move_cursor(s, +1); break;   /* B9：主菜单行移动用 WHEEL */
    case ACT_WHEEL_CCW: move_cursor(s, -1); break;
    case ACT_LEFT:
        if (s->depth) go_back(s);
        else select_category(s, (s->category + g_menu_category_count - 1) % g_menu_category_count);
        break;
    case ACT_RIGHT:
        if (!s->depth) select_category(s, (s->category + 1) % g_menu_category_count);
        break;
    case ACT_ENTER: enter_item(s); break;
    case ACT_BACK:  go_back(s); break;
    case ACT_MENU:
        s->visible = !s->visible;
        s->ev_menu_close++;
        note(s, s->visible ? "menu: overlay opened" : "menu: overlay closed (hand back)");
        break;
    case ACT_SELECT_CATEGORY: select_category(s, act->a); break;
    case ACT_SELECT_SUBTAB:   select_subtab(s, act->a); break;
    case ACT_SELECT_ROW:      select_row(s, act->a); break;
    case ACT_PAGE_TURN:
        scroll_by(s, OV_VISIBLE_ROWS);
        note(s, "bottom bar: page turn");
        break;
    case ACT_TAP: {
        hit_result_t h = menu_hit_test(s, act->a, act->b);
        switch (h.zone) {
        case ZONE_SIDEBAR: select_category(s, h.index); break;
        case ZONE_SUBTAB:  select_subtab(s, h.index); break;
        case ZONE_LIST: {
            int cursor = s->depth ? s->child_cursor : s->cursor;
            int scroll = s->depth ? s->child_scroll : s->scroll;
            if (scroll + h.index == cursor) {
                enter_item(s);                 /* 单击即入（再次点击选中行） */
            } else {
                select_row(s, h.index);        /* 整行直选 */
                enter_item(s);                 /* 单击即入（A7C II：整行即按钮） */
            }
            break;
        }
        case ZONE_BOTTOM_PAGE:  s->ev_row_select++; scroll_by(s, OV_VISIBLE_ROWS); note(s, "tap: bottom page button"); break;
        case ZONE_BOTTOM_HELP:  note(s, "tap: help button (hint only, R1)"); break;
        case ZONE_BOTTOM_CLOSE:
            s->visible = 0; s->ev_menu_close++;
            note(s, "tap: MENU close (hand back)");
            break;
        default: break;
        }
        break;
    }
    case ACT_SWIPE: {
        int dy = act->d - act->b;      /* 终点 y - 起点 y */
        int dx = act->c - act->a;
        hit_result_t h0 = menu_hit_test(s, act->a, act->b);
        int rows;
        if (h0.zone != ZONE_LIST && h0.zone != ZONE_SUBTAB && h0.zone != ZONE_NONE) {
            note(s, "swipe: outside list band, ignored");
            break;
        }
        if ((dy < 0 ? -dy : dy) < 56 || (dy < 0 ? -dy : dy) < (dx < 0 ? -dx : dx)) {
            note(s, "swipe: below 56px threshold or not vertical, ignored");
            break;
        }
        /* 手指上滑(dy<0) → 视口向后滚动；手指下滑 → 视口向前 */
        rows = -(dy / OV_ROW_H);
        if (rows == 0) rows = dy < 0 ? 1 : -1;
        scroll_by(s, rows);
        break;
    }
    default: break;
    }
}
