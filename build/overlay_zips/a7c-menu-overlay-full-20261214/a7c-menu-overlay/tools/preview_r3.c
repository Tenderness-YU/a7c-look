/* preview_r3.c — R3 Fn 12 宫格独立宿主预览驱动（自己的 main）
 * 用法: preview_r3 <输出目录>
 * 输出: evidence/host-preview-r3/ 下的 .ppm（用 tools/ppm2png.py 转 PNG）+ states.log
 *       + fn-12grid-walkthrough.log（12 格逐格注入走查）
 * 场景: r3-1 宫格全景 / r3-2 点格选中+标题联动(4 例含创意外观) /
 *       r3-3 Fn 子页(JPEG影像尺寸, 对照 pages/130) / r3-4 变更·返回操作条 /
 *       r3-5 派发纪律(B10 冷却 + Fn 开合拒发) / 12 格逐格走查。
 * 行格式模仿批1 src/host_preview.c 的 ACT/SHOT 约定。
 * 本文件为宿主侧，可自由用 libc（文件 IO/时钟）；fn_grid.c 本身 freestanding。
 */
#include "fn_grid.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned char fb[FN_FB_W * FN_FB_H * 3];
static FILE *logf;
static fn_grid_state_t g_s;

static const char *key_name(uint32_t k)
{
    switch (k) {
    case FN_KEY_TACT_UP:    return "U";
    case FN_KEY_TACT_DOWN:  return "D";
    case FN_KEY_TACT_LEFT:  return "L";
    case FN_KEY_TACT_RIGHT: return "R";
    case FN_KEY_TACT_ENTER: return "E";
    case FN_KEY_TACT_MENU:  return "M";
    default:                return "?";
    }
}

static void bfs_str(int from, int to, char *out, size_t cap)
{
    uint32_t keys[FN_SLOTS];
    int n = fn_grid_bfs_path(from, to, keys, FN_SLOTS);
    size_t m = 0;
    int i;
    out[0] = 0;
    if (n < 0) { snprintf(out, cap, "bfs-err(%d)", n); return; }
    m += (size_t)snprintf(out + m, cap - m, "bfs(%d->%d)n=%d [", from, to, n);
    for (i = 0; i < n && m + 12 < cap; ++i) {
        m += (size_t)snprintf(out + m, cap - m, "%s%03X", i ? " " : "", (unsigned)keys[i]);
    }
    snprintf(out + m, cap - m, "]");
}

static void save_ppm(const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    fn_grid_render(&g_s, fb);
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6\n%d %d\n255\n", FN_FB_W, FN_FB_H);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
    fprintf(logf,
            "SHOT %s | cursor=%d title=%s subpage=%d fn_open=%d real=%d | "
            "ev_tap=%u ev_key=%u ev_open=%u ev_close=%u ev_sub=%u ev_act=%u | %s\n",
            name, g_s.cursor, g_s.cells[g_s.title_idx].name, g_s.subpage, g_s.fn_open,
            g_s.real_slot, g_s.ev_fn_tap, g_s.ev_key_dispatched, g_s.ev_fn_open,
            g_s.ev_fn_close, g_s.ev_subpage, g_s.ev_action, g_s.last_event);
}

static void act_tap(const char *dir, const char *shot, int x, int y)
{
    char bs[96];
    int from = g_s.real_slot;
    int hit = fn_grid_hit_test(&g_s, x, y);
    int ret;
    if (hit >= 0 && hit < FN_SLOTS)
        bfs_str(from, hit, bs, sizeof bs);
    else
        snprintf(bs, sizeof bs, "bfs n/a (bar key %d)", hit);
    fprintf(logf, "ACT tap(%d,%d) %s ", x, y, bs);
    ret = fn_grid_tap(&g_s, x, y);
    fprintf(logf, "-> ret=%d %s\n", ret, g_s.last_event);
    if (shot) save_ppm(dir, shot);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    char path[512], wpath[512], bs[96];
    FILE *wf;
    int slot, ret;

    snprintf(path, sizeof path, "%s/states.log", dir);
    logf = fopen(path, "w");
    if (!logf) { perror(path); return 1; }
    snprintf(wpath, sizeof path, "%s/fn-12grid-walkthrough.log", dir);
    wf = fopen(wpath, "w");
    if (!wf) { perror(wpath); return 1; }

    /* ---------- r3-1 宫格全景（含标题联动初始态：创意外观） ---------- */
    fn_grid_init(&g_s);
    save_ppm(dir, "r3-1-fn-grid-full");

    /* ---------- r3-2 点格选中态变化 + 标题联动（4 例，含创意外观） ---------- */
    act_tap(dir, "r3-2a-tap-slot3-person", 374, 337);   /* slot3 美肤效果(推定) */
    act_tap(dir, "r3-2b-tap-slot0-look", 53, 337);      /* slot0 创意外观 */
    act_tap(dir, "r3-2c-tap-slot6-awb", 53, 398);       /* slot6 白平衡 */
    act_tap(dir, "r3-2d-tap-slot2-steady", 267, 337);   /* slot2 防抖 */

    /* ---------- r3-3 Fn 子页：点「JPEG影像尺寸」类格（对照 pages/130） ---------- */
    act_tap(dir, "r3-3-fn-subpage-jpeg", 587, 398);     /* slot11 JPEG影像尺寸 → 子页 */

    /* ---------- r3-4 底部「变更/返回」操作条各一 ---------- */
    act_tap(dir, "r3-4a-bar-change", 340, 454);         /* 变更：派发语义记账 */
    act_tap(dir, "r3-4b-bar-back", 540, 454);           /* 返回：关子页 */

    /* ---------- r3-5 派发纪律：B10 冷却 + Fn 开合判定（画面不迁移，仅记账） ---------- */
    fprintf(logf, "ACT dispatch(%s ENTER,%llu) ", key_name(FN_KEY_TACT_ENTER),
            (unsigned long long)g_s.now_ms);
    ret = fn_dispatch_key(FN_KEY_TACT_ENTER, g_s.now_ms);
    fprintf(logf, "-> ret=%d (expect 0)\n", ret);
    fprintf(logf, "ACT dispatch(%s ENTER,+100ms) ", key_name(FN_KEY_TACT_ENTER));
    ret = fn_dispatch_key(FN_KEY_TACT_ENTER, g_s.now_ms + 100);
    fprintf(logf, "-> ret=%d (expect -4 cooldown B10)\n", ret);
    fn_grid_set_open(&g_s, 0);
    fprintf(logf, "ACT fn-close+dispatch(%s ENTER,+1000ms) ", key_name(FN_KEY_TACT_ENTER));
    ret = fn_dispatch_key(FN_KEY_TACT_ENTER, g_s.now_ms + 1000);
    fprintf(logf, "-> ret=%d (expect -3 fn-closed fail-closed)\n", ret);
    fn_grid_set_open(&g_s, 1);
    save_ppm(dir, "r3-5-dispatch-guard");

    /* ---------- 12 格逐格注入走查 ---------- */
    g_s.now_ms += 1000;   /* 推进逻辑时钟越过 B10 冷却窗（r3-5 刚演示过冷却） */
    fprintf(logf, "ACT clock +=1000ms (walk start, now=%llu)\n",
            (unsigned long long)g_s.now_ms);
    fprintf(wf, "# fn-12grid-walkthrough — R3 12 格逐格命中走查（宿主预览实测记录）\n");
    fprintf(wf, "# 列: 格号/格名/注入坐标/选中项前后/BFS 键路径/派发/判定\n");
    fprintf(wf, "# 键码: R=0x1AF L=0x015 D=0x030 U=0x003 E=0x1AC(ENTER 追加)；"
                "BFS 语义=FN_BFS_REAL_TRANSITIONS(A7C 实机键转义)\n");
    for (slot = 0; slot < FN_SLOTS; ++slot) {
        int x = FN_CELL_X(slot % FN_COLS) + FN_CELL_W / 2;
        int y = ((slot / FN_COLS) ? FN_ROW1_Y : FN_ROW0_Y) +
                ((slot / FN_COLS) ? FN_ROW1_H : FN_ROW0_H) / 2;
        int before_cur = g_s.cursor;
        char before_title[64];
        int from = g_s.real_slot;
        strcpy(before_title, g_s.cells[g_s.title_idx].name);
        bfs_str(from, slot, bs, sizeof bs);
        ret = fn_grid_tap(&g_s, x, y);
        fprintf(wf,
                "slot=%02d name=%s tap=(%d,%d) before:cursor=%d title=%s "
                "after:cursor=%d title=%s %s dispatch:%s verdict:%s\n",
                slot, g_s.cells[slot].name, x, y, before_cur, before_title,
                g_s.cursor, g_s.cells[g_s.title_idx].name, bs,
                g_s.last_event,
                (ret == slot) ? "PASS 选中迁移+标题联动" :
                (ret == FN_ERR_EMPTY) ? "PASS 空槽拒投(B58 无操作)" : "CHECK");
        fprintf(logf, "ACT walk tap(%d,%d) slot=%d %s -> ret=%d %s\n",
                x, y, slot, bs, ret, g_s.last_event);
    }
    save_ppm(dir, "r3-6-walk-final");
    fclose(wf);
    fclose(logf);
    printf("preview_r3: done -> %s (dispatch_count=%u)\n", dir, fn_dispatch_count());
    return 0;
}
