/* preview_r5.c — R5 创意外观入口 + LOOK 档位浮层独立宿主预览驱动（自己的 main）
 * 用法: preview_r5 <输出目录>
 * 输出: evidence/host-preview-r5/ 下的 .ppm（用 tools/ppm2png.py 转 PNG）+ states.log
 *       + look-18slot-walkthrough.log（18 档逐槽注入走查 + 16 档对装模拟 + 纪律测试）。
 * 场景（任务书三场景全覆盖）:
 *   ① r5-1/r5-2a  叠层菜单内「创意外观」入口行高亮 → 点行开 LOOK 浮层
 *   ② r5-2b/r5-2c Fn 宫格入口 slot0=创意外观（129 形态）→ 点格开 LOOK 浮层
 *   ③ r5-3..r5-5  LOOK 档位浮层列表（FL/FL2/FL3 行 + 选中态 / 翻页 / 强度条）
 *   另: r5-6 离开关闭、r5-7 纪律（冷却/fail-closed/B27 哨兵）。
 * 行格式模仿批1 src/host_preview.c 与 tools/preview_r3.c 的 ACT/SHOT 约定。
 * 本文件为宿主侧，可自由用 libc；look_entry.c 本身 freestanding。
 */
#include "look_entry.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned char fb[LOOK_FB_W * LOOK_FB_H * 3];
static FILE *logf;
static FILE *wf;
static look_entry_state_t g_s;

/* 行中心坐标（几何=look_entry.h LOOK_LIST_Y0/ROW_PITCH/ROW_H；量测口径见 measure §[4]） */
static int row_cx(void) { return LOOK_LIST_X + LOOK_LIST_W / 2; }
static int row_cy(int row) { return LOOK_LIST_Y0 + row * LOOK_ROW_PITCH + LOOK_ROW_H / 2; }

static const char *slot_name(int slot)
{
    int n = 0;
    const look_slot_info_t *t = look_entry_slots(&n);
    return (slot >= 0 && slot < n) ? t[slot].short_name : "?";
}

static void save_ppm(const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    look_entry_render(&g_s, fb);
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6\n%d %d\n255\n", LOOK_FB_W, LOOK_FB_H);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
    fprintf(logf,
            "SHOT %s | visible=%d scene=%d cursor=%d n_slots=%d sel=%d page=%d strength=%d | "
            "ev_open=%u ev_select=%u ev_close=%u ev_dispatch=%u ev_page=%u ev_strength=%u "
            "ev_miss=%u | %s\n",
            name, g_s.visible, g_s.scene, g_s.cursor, g_s.n_slots, g_s.sel, g_s.page,
            g_s.strength, g_s.ev_open, g_s.ev_select, g_s.ev_close, g_s.ev_dispatch,
            g_s.ev_page, g_s.ev_strength, g_s.ev_miss, g_s.last_event);
}

static void act_tap(const char *dir, const char *shot, int x, int y, unsigned long long dt)
{
    int hit = look_entry_hit_test(&g_s, x, y);
    int ret;
    g_s.now_ms += dt;
    fprintf(logf, "ACT tap(%d,%d) hit=%d ", x, y, hit);
    ret = look_entry_tap(&g_s, x, y, g_s.now_ms);
    fprintf(logf, "-> ret=%d %s\n", ret, g_s.last_event);
    if (shot) save_ppm(dir, shot);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    char path[512], wpath[512];
    int slot, ret, before_sel;

    snprintf(path, sizeof path, "%s/states.log", dir);
    logf = fopen(path, "w");
    if (!logf) { perror(path); return 1; }
    snprintf(wpath, sizeof path, "%s/look-18slot-walkthrough.log", dir);
    wf = fopen(wpath, "w");
    if (!wf) { perror(wpath); return 1; }

    /* ---------- ① 叠层菜单内入口高亮 → 点行开浮层 ---------- */
    look_entry_init(&g_s);
    g_s.scene = LOOK_SCENE_MENU;
    g_s.sel = 0;
    save_ppm(dir, "r5-1-menu-entry");
    act_tap(dir, "r5-2a-menu-look-open", 300, 152, 500);  /* 创意外观入口行 */

    /* ---------- ② Fn 宫格入口 slot0=创意外观（129 形态）→ 点格开浮层 ---------- */
    look_entry_init(&g_s);
    g_s.scene = LOOK_SCENE_FN;
    g_s.sel = 0;
    save_ppm(dir, "r5-2b-fn-entry");
    act_tap(dir, "r5-2c-fn-look-open", 53, 337, 500);     /* Fn slot0 创意外观 */

    /* ---------- ③ LOOK 档位浮层：FL/FL2/FL3 行 + 选中态 ---------- */
    look_entry_init(&g_s);
    g_s.scene = LOOK_SCENE_MENU;
    g_s.now_ms = 1000;
    act_tap(dir, 0, 300, 152, 0);                     /* 入口开浮层（无截图） */
    act_tap(dir, "r5-3-look-popup", row_cx(), row_cy(1), 500);  /* 点 FL2 行 → sel=1 高亮 */

    /* ---------- 翻页 + 点档（page1: 槽7..13）+ 强度条（page2） ---------- */
    act_tap(dir, 0, row_cx(), row_cy(LOOK_ROW_NEXT), 500);       /* 下一页 */
    save_ppm(dir, "r5-4a-page2");
    act_tap(dir, "r5-4b-page2-apply", row_cx(), row_cy(2), 500); /* 槽9 富士NN */
    act_tap(dir, 0, row_cx(), row_cy(LOOK_ROW_NEXT), 500);       /* 下一页 → page2 */
    act_tap(dir, "r5-5-page3-strength", 480, 444, 500);          /* 强度条 ~50% */

    /* ---------- 离开 → 关浮层（回到菜单入口场景） ---------- */
    act_tap(dir, "r5-6-close", 570, 47, 500);

    /* ---------- r5-7 纪律：冷却 / fail-closed / B27 哨兵 ---------- */
    fprintf(logf, "ACT guard: reopen entry\n");
    (void)look_entry_tap(&g_s, 300, 152, g_s.now_ms + 500);
    fprintf(logf, "ACT apply(FL2, +0ms) ");
    ret = look_entry_apply_slot(&g_s, 1, g_s.now_ms + 500);
    fprintf(logf, "-> ret=%d (expect 0)\n", ret);
    fprintf(logf, "ACT apply(FL3, +100ms) ");
    ret = look_entry_apply_slot(&g_s, 2, g_s.now_ms + 600);
    fprintf(logf, "-> ret=%d (expect -4 cooldown B10)\n", ret);
    fprintf(logf, "ACT apply(slot99) ");
    ret = look_entry_apply_slot(&g_s, 99, g_s.now_ms + 2000);
    fprintf(logf, "-> ret=%d (expect -2 slot invalid fail-closed)\n", ret);
    fprintf(logf, "ACT close+apply(FL3,+3000ms) ");
    g_s.visible = 0;
    ret = look_entry_apply_slot(&g_s, 2, g_s.now_ms + 3000);
    fprintf(logf, "-> ret=%d (expect -3 closed fail-closed)\n", ret);
    g_s.visible = 1;
    fprintf(logf, "ACT tap(32767,32767) ");
    ret = look_entry_tap(&g_s, 32767, 32767, g_s.now_ms + 4000);
    fprintf(logf, "-> ret=%d (expect -1 B27 sentinel miss)\n", ret);
    fprintf(logf, "ACT tap(120,%d) empty-row(page2 row6 -> id>=18) ", row_cy(6));
    g_s.page = 2;
    ret = look_entry_tap(&g_s, row_cx(), row_cy(6), g_s.now_ms + 5000);
    fprintf(logf, "-> ret=%d (expect -1 miss: 无槽位空行)\n", ret);
    save_ppm(dir, "r5-7-dispatch-guard");

    /* ---------- 18 档逐槽注入走查（走查表数据源） ---------- */
    look_entry_init(&g_s);
    g_s.scene = LOOK_SCENE_MENU;
    g_s.sel = -1;                      /* 未选态起走查 */
    g_s.now_ms = 100000;
    (void)look_entry_tap(&g_s, 300, 152, g_s.now_ms);   /* 入口开浮层 */
    fprintf(wf, "# look-18slot-walkthrough — R5 18 档逐槽命中走查（宿主预览实测记录）\n");
    fprintf(wf, "# 列: 槽号/短名/注入坐标/选中前后/命中/返回/判定\n");
    fprintf(wf, "# 走法: 浮层每页 7 档，页0=槽0-6 页1=槽7-13 页2=槽14-17；"
                "翻页点「上一页/下一页」；行中心=(%d, 84+44*行+18)\n", row_cx());
    fprintf(wf, "# apply 桩纪律: 一次一发 + B10 300ms 冷却（逐槽间隔 500ms）+ fail-closed；"
                "实机=write(0x7E5D) FD_APPLY(packed, slot+1)\n");
    for (slot = 0; slot < LOOK_SLOTS_18; ++slot) {
        int page = slot / LOOK_ROWS_PER_PAGE;
        int row = slot % LOOK_ROWS_PER_PAGE;
        int hit;
        while (g_s.page < page) {
            look_entry_tap(&g_s, row_cx(), row_cy(LOOK_ROW_NEXT), g_s.now_ms);
            g_s.now_ms += 500;
        }
        before_sel = g_s.sel;
        hit = look_entry_hit_test(&g_s, row_cx(), row_cy(row));
        g_s.now_ms += 500;
        ret = look_entry_tap(&g_s, row_cx(), row_cy(row), g_s.now_ms);
        fprintf(wf,
                "slot=%02d name=%s tap=(%d,%d) hit=%d before:sel=%d after:sel=%d page=%d "
                "ret=%d %s verdict:%s\n",
                slot, slot_name(slot), row_cx(), row_cy(row), hit, before_sel, g_s.sel,
                g_s.page, ret, g_s.last_event,
                (ret == slot && g_s.sel == slot) ? "PASS 选中迁移+apply 记账" : "CHECK");
    }
    /* 端点钳位 + 强度 + 离开 回执 */
    g_s.now_ms += 500;
    ret = look_entry_tap(&g_s, row_cx(), row_cy(LOOK_ROW_NEXT), g_s.now_ms);
    fprintf(wf, "page=2 下一页（端点钳位） ret=%d %s verdict:%s\n", ret, g_s.last_event,
            (ret == LOOK_HIT_NEXT) ? "PASS 钳位不越界" : "CHECK");
    g_s.now_ms += 500;
    ret = look_entry_tap(&g_s, 610, 444, g_s.now_ms);
    fprintf(wf, "strength tap=(610,444) ret=%d strength=%d %s verdict:%s\n",
            ret, g_s.strength, g_s.last_event,
            (ret == LOOK_HIT_STRENGTH && g_s.strength == 100) ? "PASS 强度->100%" : "CHECK");
    g_s.now_ms += 500;
    ret = look_entry_tap(&g_s, 570, 47, g_s.now_ms);
    fprintf(wf, "close tap=(570,47) ret=%d visible=%d %s verdict:%s\n",
            ret, g_s.visible, g_s.last_event,
            (ret == LOOK_HIT_CLOSE && g_s.visible == 0) ? "PASS 关闭回入口场景" : "CHECK");
    /* B27 哨兵 */
    ret = look_entry_hit_test(&g_s, 32767, 32767);
    fprintf(wf, "sentinel (32767,32767) hit=%d verdict:%s\n", ret,
            (ret == LOOK_HIT_NONE) ? "PASS B27 哨兵判 miss" : "CHECK");

    /* ---------- 16 档对装模拟（n_slots=16：槽16/17 空行拒投 B58/B65） ---------- */
    look_entry_init(&g_s);
    g_s.n_slots = LOOK_SLOTS_16;
    g_s.sel = 15;
    g_s.now_ms = 200000;
    (void)look_entry_tap(&g_s, 300, 152, g_s.now_ms);
    g_s.page = 2;                      /* 直接落在第 3 页（槽14..17 行） */
    g_s.now_ms += 500;
    ret = look_entry_tap(&g_s, row_cx(), row_cy(2), g_s.now_ms);   /* 槽16 */
    fprintf(wf, "16-pack slot=16 tap=(%d,%d) ret=%d sel=%d %s verdict:%s\n",
            row_cx(), row_cy(2), ret, g_s.sel, g_s.last_event,
            (ret == LOOK_ERR_EMPTY && g_s.sel == 15) ? "PASS 空槽拒投(B58/B65)" : "CHECK");
    g_s.now_ms += 500;
    ret = look_entry_tap(&g_s, row_cx(), row_cy(3), g_s.now_ms);   /* 槽17 */
    fprintf(wf, "16-pack slot=17 tap=(%d,%d) ret=%d sel=%d %s verdict:%s\n",
            row_cx(), row_cy(3), ret, g_s.sel, g_s.last_event,
            (ret == LOOK_ERR_EMPTY && g_s.sel == 15) ? "PASS 空槽拒投(B58/B65)" : "CHECK");

    fclose(wf);
    fclose(logf);
    printf("preview_r5: done -> %s (apply_count=%u)\n", dir, look_entry_apply_count());
    return 0;
}
