/* host_preview.c — 主机端预览：把叠层状态渲染为 PPM（快速几何校核 + 场景证据）
 * 用法: host_preview <输出目录>
 * 输出: *.ppm（RGB888）+ states.log（动作→状态记录）
 */
#include "menu_types.h"
#include "overlay_render.h"
#include "fn_grid.h"
#include "my_menu.h"
#include "confirm_touch.h"
#include "look_entry.h"
#include "interval_shot.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned char fb[OV_FB_W * OV_FB_H * 3];
static FILE *logf;

static void save_ppm(const char *dir, const char *name, const menu_state_t *s)
{
    char path[512];
    FILE *f;
    ov_render(fb, s);
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6\n%d %d\n255\n", OV_FB_W, OV_FB_H);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
    fprintf(logf, "SHOT %s | cat=%s subtab=%s depth=%d cursor=%d scroll=%d | %s\n",
            name, g_menu[s->category].crumb_name,
            menu_current_page(s)->name, s->depth,
            menu_page_cursor(s), menu_page_first_visible(s), s->last_event);
}

static void act(menu_state_t *s, act_type_t t, int a, int b, int c, int d)
{
    menu_action_t m = {t, a, b, c, d};
    fprintf(logf, "ACT type=%d(%d,%d,%d,%d) ", (int)t, a, b, c, d);
    menu_apply(s, &m);
    fprintf(logf, "-> %s\n", s->last_event);
}

/* ---- 批2 集成：R3 Fn 宫格 / R4 我的菜单 驱动（同帧缓冲，独立渲染核） ---- */
static void write_ppm(const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6\n%d %d\n255\n", OV_FB_W, OV_FB_H);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
}

static void fn_save(const char *dir, const char *name, const fn_grid_state_t *s)
{
    fn_grid_render(s, fb);
    write_ppm(dir, name);
    fprintf(logf, "SHOT %s | fn: cursor=%d title=%d subpage=%d open=%d | %s\n",
            name, s->cursor, s->title_idx, s->subpage, s->fn_open, s->last_event);
}

static void mm_save(const char *dir, const char *name, const my_menu_state_t *s)
{
    my_menu_render(s, fb);
    write_ppm(dir, name);
    fprintf(logf, "SHOT %s | mymenu: mode=%d tab=%d page=%d cat=%d row=%d items=%d/%d show=%d | %s\n",
            name, (int)s->mode, s->tab, s->page, s->cat, s->row,
            s->item_count[0], s->item_count[1], s->show_from_my_menu, s->last_event);
}

/* ---- 批3 集成：R6 原生确认框（同帧缓冲，独立渲染核） ---- */
static void ct_save(const char *dir, const char *name, const confirm_touch_state_t *s)
{
    confirm_touch_render(s, fb);
    write_ppm(dir, name);
    fprintf(logf, "SHOT %s | confirm: visible=%d kind=%d focus=%d hit=%d ev_enter=%u ev_menu=%u "
            "enter_disp=%u menu_disp=%u | %s\n",
            name, s->visible, s->kind, s->focus, s->button_hit,
            s->ev_enter, s->ev_menu, s->enter_dispatched, s->menu_dispatched, s->last_event);
}

/* ---- 批3 集成：R5 LOOK 浮层（同帧缓冲，独立渲染核） ---- */
static void lk_save(const char *dir, const char *name, const look_entry_state_t *s)
{
    look_entry_render(s, fb);
    write_ppm(dir, name);
    fprintf(logf, "SHOT %s | look: visible=%d scene=%d cursor=%d n=%d sel=%d page=%d "
            "strength=%d ev_open=%u ev_select=%u ev_dispatch=%u | %s\n",
            name, s->visible, s->scene, s->cursor, s->n_slots, s->sel, s->page,
            s->strength, s->ev_open, s->ev_select, s->ev_dispatch, s->last_event);
}

/* ---- 批3 集成：R7 间隔拍摄（同帧缓冲，独立渲染核） ---- */
static void ivs_save(const char *dir, const char *name, const interval_shot_state_t *s)
{
    char est[48];
    interval_shot_render(s, fb);
    write_ppm(dir, name);
    interval_shot_est_text(s, est, sizeof est);
    fprintf(logf, "SHOT %s | ivs: visible=%d page=%d cursor=%d popup=%d interval=%us "
            "shots=%u est=%s sched=%d fired=%u | %s\n",
            name, s->visible, s->page, s->cursor, s->popup, s->interval_s,
            s->shots, est, s->sched, s->shots_fired, s->last_event);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    char path[512];
    menu_state_t s;

    snprintf(path, sizeof path, "%s/states.log", dir);
    logf = fopen(path, "w");
    if (!logf) { perror(path); return 1; }

    /* S1 初始态：AF·MF / 对焦区域（566 参照态） */
    menu_state_init(&s);
    save_ppm(dir, "s1-sidebar-full", &s);

    /* S2 子页签切换：切到 AF·MF 第 3 子页签（对焦辅助） */
    act(&s, ACT_SELECT_SUBTAB, 2, 0, 0, 0);
    save_ppm(dir, "s2-subtab-switch", &s);

    /* S3 大条目列表：回对焦区域，选中第 6 行（删除注册的AF区域）→ 566 高亮形态 */
    act(&s, ACT_SELECT_SUBTAB, 0, 0, 0, 0);
    act(&s, ACT_SELECT_ROW, 5, 0, 0, 0);
    save_ppm(dir, "s3-big-list-select", &s);

    /* S4 面包屑+页码：滑动到第 2 屏（^▼ 同现） */
    act(&s, ACT_SWIPE, 300, 380, 300, 180);   /* 手指上滑 200px → 滚动 */
    save_ppm(dir, "s4-crumb-pagenum-scroll", &s);

    /* S5 底部操作栏：页面翻页回顶 */
    act(&s, ACT_TAP, 300, 456, 0, 0);               /* 底部「页面」 */
    save_ppm(dir, "s5-bottom-bar", &s);

    /* I1 整行直选 + 单击即入（点第 3 行） */
    act(&s, ACT_SELECT_SUBTAB, 0, 0, 0, 0);
    act(&s, ACT_TAP, 300, OV_LIST_TOP + 2 * OV_ROW_H + 24, 0, 0);
    save_ppm(dir, "i1-row-tap-select-enter", &s);

    /* I2 侧栏点切：点「拍摄」分类 */
    act(&s, ACT_TAP, 32, OV_LIST_TOP + 2 * OV_ROW_H + 24, 0, 0);
    save_ppm(dir, "i2-sidebar-tap", &s);

    /* I3 子页签点切：点拍摄第 6 子页签（快门/静音） */
    act(&s, ACT_TAP, 80, OV_LIST_TOP + 5 * OV_ROW_H + 24, 0, 0);
    save_ppm(dir, "i3-subtab-tap", &s);

    /* I4 单击即入：点「静音模式设置」（▶ 下钻子页） */
    act(&s, ACT_TAP, 300, OV_LIST_TOP + 24, 0, 0);
    save_ppm(dir, "i4-drill-child", &s);
    act(&s, ACT_BACK, 0, 0, 0, 0);

    /* I5 长列表滑动滚动：对焦区域 12 项，两次上滑 */
    act(&s, ACT_TAP, 32, OV_LIST_TOP + 4 * OV_ROW_H + 24, 0, 0);   /* AF·MF */
    act(&s, ACT_SWIPE, 300, 380, 300, 140);
    save_ppm(dir, "i5-scroll-1", &s);
    act(&s, ACT_SWIPE, 300, 380, 300, 140);
    save_ppm(dir, "i5-scroll-2", &s);

    /* I6 MENU 关闭（交还原厂） */
    act(&s, ACT_MENU, 0, 0, 0, 0);
    save_ppm(dir, "i6-menu-close", &s);

    /* ==== 批2 R3：Fn 12 宫格（共享文件接线验证，同 binary 驱动） ==== */
    {
        fn_grid_state_t fs;
        fn_grid_init(&fs);
        fn_save(dir, "r3w-1-fn-grid-full", &fs);       /* 宫格全景+标题联动 */
        fn_grid_tap(&fs, 374, 337);                     /* 点格3 美肤效果 */
        fn_save(dir, "r3w-2-tap-slot3", &fs);
        fn_grid_tap(&fs, 53, 398);                      /* 点格6 白平衡 */
        fn_save(dir, "r3w-3-tap-slot6", &fs);
        fn_grid_tap(&fs, 587, 398);                     /* 点格11 → 子页态（130 形态） */
        fn_save(dir, "r3w-4-subpage", &fs);
        fn_grid_tap(&fs, 340, 454);                     /* 变更条：ENTER 派发记账 */
        fn_save(dir, "r3w-5-bar-change", &fs);
        fn_grid_tap(&fs, 540, 454);                     /* 返回条：关子页 */
        fn_save(dir, "r3w-6-bar-back", &fs);
    }

    /* ==== 批2 R4：我的菜单（共享文件接线验证） ==== */
    {
        my_menu_state_t ms;
        my_menu_init(&ms);
        mm_save(dir, "r4w-1-list", &ms);                /* LIST 双页签初始态 */
        my_menu_tap(&ms, 300, 69);                      /* 添加项目 → 选择器 p1 */
        mm_save(dir, "r4w-2-picker-p1", &ms);
        my_menu_page_next(&ms);                         /* 1/54→2/54 页码联动 */
        mm_save(dir, "r4w-3-picker-p2", &ms);
        my_menu_tap(&ms, 500, 72);                      /* 右栏行1 选中（x>=370） */
        my_menu_tap(&ms, 500, 72);                      /* 单击即入 → POSITION */
        mm_save(dir, "r4w-4-position", &ms);
        my_menu_move(&ms, 1);                           /* 放置到位置1 → LIST */
        my_menu_tap(&ms, 300, 175);                     /* 从我的菜单显示 → SETTINGS */
        mm_save(dir, "r4w-5-settings", &ms);
        my_menu_toggle(&ms);                            /* 开关翻转 */
        mm_save(dir, "r4w-6-settings-toggle", &ms);
        my_menu_set_tab(&ms, 1);                        /* 双页签切换 */
        mm_save(dir, "r4w-7-mytab2", &ms);
    }

    /* ==== 批3 R6：原生确认框触控（共享文件接线验证） ==== */
    {
        confirm_touch_state_t cs;
        confirm_touch_init(&cs);
        confirm_touch_open(&cs, CT_KIND_GENERIC);
        ct_save(dir, "r6w-1-confirm-full", &cs);        /* 确认框全景（确定/取消按钮几何） */
        confirm_touch_tap(&cs, CT_OK_X + CT_OK_W / 2, CT_BTN_Y + CT_BTN_H / 2, 1000);
        ct_save(dir, "r6w-2-tap-ok-enter", &cs);        /* 点确定 → ENTER 记账 */
        confirm_touch_open(&cs, CT_KIND_GENERIC);       /* 新一次确认（consumed 复位） */
        confirm_touch_tap(&cs, CT_CANCEL_X + CT_CANCEL_W / 2, CT_BTN_Y + CT_BTN_H / 2, 4000);
        ct_save(dir, "r6w-3-tap-cancel-menu", &cs);     /* 点取消 → MENU 记账 */
        confirm_touch_open(&cs, CT_KIND_FORMAT);        /* 格式化：只读观察态 */
        ct_save(dir, "r6w-4-format-observe", &cs);      /* 只读观察（拒派发语义） */
        confirm_touch_tap(&cs, CT_OK_X + CT_OK_W / 2, CT_BTN_Y + CT_BTN_H / 2, 8000);
        ct_save(dir, "r6w-5-format-deny", &cs);         /* 只读态点确定：拒发，计数不增 */
    }

    /* ==== 批3 R5：创意外观 LOOK 浮层（共享文件接线验证） ==== */
    {
        look_entry_state_t ls;
        look_entry_init(&ls);
        lk_save(dir, "r5w-1-menu-entry", &ls);          /* 场景A 叠层菜单「创意外观」入口行 */
        look_entry_tap(&ls, 300, 152, 1000);            /* 点入口行 → 开 LOOK 浮层 */
        lk_save(dir, "r5w-2-look-open", &ls);           /* 浮层：FL/FL2/FL3 档位列表 */
        look_entry_tap(&ls, LOOK_LIST_X + LOOK_LIST_W / 2,
                       LOOK_LIST_Y0 + 1 * LOOK_ROW_PITCH + LOOK_ROW_H / 2, 4000); /* FL2 行 */
        lk_save(dir, "r5w-3-select-fl2", &ls);          /* 点 FL2 → apply 桩切档（sel=1） */
        look_entry_init(&ls);
        ls.scene = LOOK_SCENE_FN;
        lk_save(dir, "r5w-4-fn-entry", &ls);            /* 场景B Fn 宫格 slot0=创意外观 入口 */
        look_entry_tap(&ls, 53, 337, 8000);             /* 点 Fn slot0 → 开浮层 */
        lk_save(dir, "r5w-5-fn-look-open", &ls);
    }

    /* ==== 批3 R7：间隔拍摄菜单页（共享文件接线验证） ==== */
    {
        interval_shot_state_t is;
        interval_shot_init(&is);
        ivs_save(dir, "r7w-1-page-full", &is);          /* 功能页 1/2（对照 301） */
        interval_shot_tap(&is, IVS_CHEV_X, IVS_CHEV_DN_CY, 1000);   /* ▼ → 2/2 */
        interval_shot_tap(&is, 320, IVS_ROW_TOP + 26, 4000);        /* 间隔内快门类型 行 */
        ivs_save(dir, "r7w-2-popup-shutter", &is);      /* 选项弹层（对照 306 形态） */
        interval_shot_tap(&is, IVS_POP_BAR_X + 200, IVS_POP_ROW_TOP + 24, 7000); /* 选中+关闭 */
        ivs_save(dir, "r7w-3-popup-select", &is);
        interval_shot_tap(&is, 320, IVS_ROW_TOP + IVS_ROW_PITCH + 26, 10000);   /* 拍摄间隔优先 行 */
        ivs_save(dir, "r7w-4-popup-prio", &is);         /* 选项弹层（对照 307 形态） */
        interval_shot_tap(&is, IVS_POP_BAR_X + 200, IVS_POP_ROW_TOP + 24, 13000);
        interval_shot_tap(&is, IVS_CHEV_X, IVS_CHEV_UP_CY, 16000);  /* ▲ → 1/2 */
        interval_shot_tap(&is, 320, IVS_ROW_TOP + 2 * IVS_ROW_PITCH + 26, 19000); /* 拍摄间隔 */
        interval_shot_tap(&is, IVS_POP_BAR_X + 200,
                          IVS_POP_ROW_TOP + 3 * IVS_POP_ROW_PITCH + 24, 22000);  /* 10秒 */
        interval_shot_tap(&is, 320, IVS_ROW_TOP + 3 * IVS_ROW_PITCH + 26, 25000); /* 拍摄次数 */
        interval_shot_tap(&is, IVS_POP_BAR_X + 200,
                          IVS_POP_ROW_TOP + 2 * IVS_POP_ROW_PITCH + 24, 28000);  /* 3 */
        ivs_save(dir, "r7w-5-est-linked", &is);         /* 预计时间联动：10秒×3 → 0时00分30秒 */
    }

    fclose(logf);
    printf("host_preview: done -> %s\n", dir);
    return 0;
}
