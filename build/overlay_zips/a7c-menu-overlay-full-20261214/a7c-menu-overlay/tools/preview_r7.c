/* preview_r7.c — R7 间隔拍摄独立宿主预览驱动（自己的 main）
 * 用法: preview_r7 <输出目录>
 * 输出: evidence/host-preview-r7/ 下 .ppm（tools/ppm2png.py 转 PNG）+ states.log
 * 场景: r7-1 功能页全景(对照 301) / r7-2 翻页 2/2(对照 306/307 形态) /
 *       r7-3 选项弹层「间隔内的快门类型」(场景②) / r7-4 弹层点选=B64 移动+ENTER+关闭 /
 *       r7-5 选项弹层「拍摄间隔优先」(场景③) / r7-6 点选 /
 *       r7-7 预计时间联动帧（间隔/次数改→读数行重算）/ r7-8 弹层空白(B65)+冷却(B10)守卫。
 * 单测: U1 10s×3 tick 序列 / U2 start=0 序列 / U3 预计时间计算（任务书/参照两口径）/
 *       U4 边界 0 值 fail-closed / U5 溢出钳位 / U6 拍摄间隔优先 开关语义 / U7 B10 冷却 fail-closed。
 * 行格式模仿批1 src/host_preview.c 与 tools/preview_r3.c 的 ACT/SHOT/UT 约定。
 * 本文件为宿主侧，可自由用 libc（文件 IO/逻辑时钟）；interval_shot.c 本身 freestanding。
 */
#include "interval_shot.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned char fb[IVS_FB_W * IVS_FB_H * 3];
static FILE *logf;
static interval_shot_state_t g_s;
static unsigned long long g_clock;   /* 逻辑时钟（interval_shot 不含时钟，全由本驱动喂入） */

/* ---- 调度单测记录桩（真触发注入的形状；默认桩=记账） ---- */
static unsigned long long g_fires[64];
static int g_nfires;

static int rec_shutter(void *ctx, unsigned shot_no, unsigned long long now_ms)
{
    (void)ctx; (void)shot_no;
    if (g_nfires < 64) g_fires[g_nfires++] = now_ms;
    return 0;
}

static void fires_reset(void) { g_nfires = 0; }

static void save_ppm(const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    interval_shot_render(&g_s, fb);
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6\n%d %d\n255\n", IVS_FB_W, IVS_FB_H);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
    fprintf(logf,
            "SHOT %s | page=%d cursor=%d popup=%d values=%d/%d/%d/%d/%d/%d/%d | "
            "est=%us int=%us shots=%u fired=%u sched=%d | "
            "ev_open=%u ev_row=%u ev_popup=%u ev_select=%u ev_calc=%u ev_page=%u "
            "ev_close=%u ev_miss=%u ev_shutter=%u ev_skip=%u ev_clamp=%u | %s\n",
            name, g_s.page, g_s.cursor, g_s.popup,
            g_s.values[0], g_s.values[1], g_s.values[2], g_s.values[3], g_s.values[4],
            g_s.values[5], g_s.values[6],
            g_s.start_s, g_s.interval_s, g_s.shots, g_s.shots_fired, g_s.sched,
            g_s.ev_open, g_s.ev_row, g_s.ev_popup, g_s.ev_select, g_s.ev_calc,
            g_s.ev_page, g_s.ev_close, g_s.ev_miss, g_s.ev_shutter, g_s.ev_skip,
            g_s.ev_est_clamp, g_s.last_event);
}

static int act_tap(const char *dir, const char *shot, int x, int y)
{
    int ret, hit;
    g_clock += 350;   /* 逐点节奏 > B10 300ms 冷却（同 R3 FN_KEY_PACE_MS 口径） */
    hit = interval_shot_hit_test(&g_s, x, y);
    fprintf(logf, "ACT tap(%d,%d) hit=%d now=%llu ", x, y, hit, g_clock);
    ret = interval_shot_tap(&g_s, x, y, g_clock);
    fprintf(logf, "-> ret=%d %s\n", ret, g_s.last_event);
    if (shot) save_ppm(dir, shot);
    return ret;
}

static int ut_ok = 1;

static const char *row_name(int row)
{
    static const char *const names[IVS_ROW_N] = {
        "间隔拍摄", "拍摄开始时间", "拍摄间隔", "拍摄次数", "AE跟踪灵敏度",
        "间隔内的快门类型", "拍摄间隔优先"
    };
    return (row >= 0 && row < IVS_ROW_N) ? names[row] : "?";
}

static void ut_check(const char *id, const char *desc, int cond)
{
    fprintf(logf, "UT %s %s -> %s\n", id, desc, cond ? "PASS" : "FAIL");
    if (!cond) ut_ok = 0;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    char path[512], est[32];

    snprintf(path, sizeof path, "%s/states.log", dir);
    logf = fopen(path, "w");
    if (!logf) { perror(path); return 1; }

    /* ---------- r7-1 功能页全景（对照 301：关/1秒/3秒/30/中 + 拍摄时间读数） ---------- */
    interval_shot_init(&g_s);
    interval_shot_est_text(&g_s, est, sizeof est);
    fprintf(logf, "ACT init est='%s' (任务书口径 间隔3s×次数30=90s=0时01分30秒；"
                "参照 301 显示 0时01分27秒=29×3 口径，见 notes 不确定项)\n", est);
    save_ppm(dir, "r7-1-page1-full");

    /* ---------- r7-2 翻页 2/2（▼→2/2，光标=间隔内的快门类型，对照 306） ---------- */
    act_tap(dir, "r7-2-page2-shutter-row", IVS_CHEV_X, IVS_CHEV_DN_CY);

    /* ---------- r7-3 选项弹层「间隔内的快门类型」（场景②，点值行→选项行） ---------- */
    act_tap(dir, "r7-3-popup-shutter-type", 320, IVS_ROW_TOP + 26);

    /* ---------- r7-4 点「机械快门」= B64 单击一次=移动+ENTER+关闭 ---------- */
    act_tap(dir, "r7-4-popup-shutter-select",
            IVS_POP_BAR_X + 200, IVS_POP_ROW_TOP + IVS_POP_ROW_PITCH + 24);

    /* ---------- r7-5 选项弹层「拍摄间隔优先」（场景③） ---------- */
    act_tap(dir, "r7-5-popup-prio", 320, IVS_ROW_TOP + IVS_ROW_PITCH + 26);

    /* ---------- r7-6 点「开」= B64 移动+ENTER+关闭（间隔优先=开 联动调度语义） ---------- */
    act_tap(dir, "r7-6-popup-prio-select",
            IVS_POP_BAR_X + 200, IVS_POP_ROW_TOP + IVS_POP_ROW_PITCH + 24);

    /* ---------- r7-7 预计时间联动帧：回 1/2 改间隔 10秒、次数 3 → 读数 0时00分30秒 ---------- */
    act_tap(dir, 0, IVS_CHEV_X, IVS_CHEV_UP_CY);                       /* ▲ 回 1/2 */
    act_tap(dir, 0, 320, IVS_ROW_TOP + 2 * IVS_ROW_PITCH + 26);        /* 拍摄间隔 行 */
    act_tap(dir, 0, IVS_POP_BAR_X + 200, IVS_POP_ROW_TOP + 3 * IVS_POP_ROW_PITCH + 24); /* 10秒 */
    act_tap(dir, 0, 320, IVS_ROW_TOP + 3 * IVS_ROW_PITCH + 26);        /* 拍摄次数 行 */
    act_tap(dir, 0, IVS_POP_BAR_X + 200, IVS_POP_ROW_TOP + 2 * IVS_POP_ROW_PITCH + 24); /* 3 */
    interval_shot_est_text(&g_s, est, sizeof est);
    fprintf(logf, "ACT est-recalc -> '%s' (10秒×3=30s=0时00分30秒)\n", est);
    save_ppm(dir, "r7-7-est-linked");

    /* ---------- r7-8 守卫：B65 弹层空白 / B10 冷却 / 只读读数行 ---------- */
    act_tap(dir, 0, 320, IVS_ROW_TOP + 26);                            /* 开 间隔拍摄 弹层 */
    save_ppm(dir, "r7-8a-popup-enable-open");
    act_tap(dir, 0, 320, 300);                                          /* 体区空白 → B65 */
    fprintf(logf, "GUARD B65 blank tap ret above (expect -2 empty); popup=%d\n", g_s.popup);
    {
        int r1, r2;
        g_clock += 350;
        (void)interval_shot_tap(&g_s, 320, IVS_ROW_TOP + 26, g_clock);      /* 开弹层 @t */
        r1 = interval_shot_tap(&g_s, IVS_POP_BAR_X + 200,
                               IVS_POP_ROW_TOP + 24, g_clock);              /* 选「关」@t */
        (void)interval_shot_tap(&g_s, 320, IVS_ROW_TOP + 26, g_clock + 50); /* 再开弹层 */
        r2 = interval_shot_tap(&g_s, IVS_POP_BAR_X + 200,
                               IVS_POP_ROW_TOP + IVS_POP_ROW_PITCH + 24,
                               g_clock + 100);                              /* @t+100 → B10 */
        fprintf(logf, "GUARD B10 select1 ret=%d (expect >=0 命中选项 id) select2 ret=%d "
                    "(expect -4 cooldown fail-closed, 值不迁移/弹层不动)\n", r1, r2);
    }
    act_tap(dir, 0, 20, 454);                                          /* 弹层外 → B44 取消 */
    act_tap(dir, "r7-8b-after-guards", IVS_STRIP_W + 20, IVS_READOUT_CY); /* 只读读数行 ev_calc */

    /* ================= 逐行/逐弹层走查（rows 0..6：开弹层→逐选项点选→B64 核对） ================= */
    fprintf(logf, "\n---- row/popup walkthrough (逐行/逐弹层) ----\n");
    interval_shot_init(&g_s);
    g_clock = 2000000;
    {
        int row, k, n, ret;
        for (row = 0; row < IVS_ROW_N; ++row) {
            int yrow;
            if (row == IVS_PAGE1_ROWS) {
                g_clock += 350;
                ret = interval_shot_tap(&g_s, IVS_CHEV_X, IVS_CHEV_DN_CY, g_clock);  /* ▼ → 2/2 */
                fprintf(logf, "WALK page-flip ret=%d page=%d\n", ret, g_s.page);
            }
            yrow = IVS_ROW_TOP + (row % IVS_PAGE1_ROWS) * IVS_ROW_PITCH + 26;
            (void)interval_shot_row_opts(row, &n);
            g_clock += 350;
            ret = interval_shot_tap(&g_s, 320, yrow, g_clock);
            fprintf(logf, "WALK row=%d [%s] tap=(320,%d) ret=%d popup=%d %s\n",
                    row, row_name(row), yrow, ret, g_s.popup, g_s.last_event);
            for (k = 0; k < n; ++k) {
                int yopt = IVS_POP_ROW_TOP + k * IVS_POP_ROW_PITCH + 24;
                int before = g_s.values[row];
                g_clock += 350;
                ret = interval_shot_tap(&g_s, IVS_POP_BAR_X + 200, yopt, g_clock);
                fprintf(logf, "  opt#%d tap=(%d,%d) ret=%d value:%d->%d popup_after=%d | %s\n",
                        k, IVS_POP_BAR_X + 200, yopt, ret, before, g_s.values[row], g_s.popup,
                        (g_s.values[row] == k && g_s.popup == -1 && ret == IVS_HIT_POPUP_OPT0 + k)
                            ? "PASS B64 move+ENTER+close" : "CHECK");
                if (k + 1 < n) {           /* 重开弹层测下一选项 */
                    g_clock += 350;
                    (void)interval_shot_tap(&g_s, 320, yrow, g_clock);
                }
            }
        }
    }
    {   /* 只读读数行 + 关闭区（MENU↩）逐项 */
        int ret;
        g_clock += 350;
        ret = interval_shot_tap(&g_s, IVS_STRIP_W + 20, IVS_READOUT_CY, g_clock);
        fprintf(logf, "WALK est-row tap=(75,394) ret=%d ev_calc=%u | %s\n",
                ret, g_s.ev_calc, g_s.last_event);
        g_clock += 350;
        ret = interval_shot_tap(&g_s, 540, 454, g_clock);
        fprintf(logf, "WALK close-zone tap=(540,454) ret=%d visible=%d | %s\n",
                ret, g_s.visible, g_s.last_event);
        g_clock += 350;
        ret = interval_shot_tap(&g_s, 320, 71, g_clock);
        fprintf(logf, "WALK tap-after-close ret=%d (expect -3 fail-closed) | %s\n",
                ret, g_s.last_event);
    }

    /* ================= 调度状态机单测（宿主内自测） ================= */
    fprintf(logf, "\n---- scheduler unit tests (tick 逻辑时钟) ----\n");
    interval_shot_set_shutter_fn(rec_shutter, 0);

    /* U1: 10s 间隔 ×3 张（走选项表：间隔=10秒 次数=3 开始=1秒）期望 tick 序列 1000/11000/21000 */
    interval_shot_init(&g_s);
    (void)interval_shot_set_opt(&g_s, IVS_ROW_INTERVAL, 3);  /* 10秒 */
    (void)interval_shot_set_opt(&g_s, IVS_ROW_SHOTS, 2);     /* 3 */
    fires_reset();
    ut_check("U1a", "sched_start ret=0", interval_shot_sched_start(&g_s, 0) == IVS_OK);
    ut_check("U1b", "tick(500) no fire", interval_shot_tick(&g_s, 500) == 0);
    ut_check("U1c", "tick(1000) fire#1", interval_shot_tick(&g_s, 1000) == 1);
    ut_check("U1d", "tick(10999) no fire", interval_shot_tick(&g_s, 10999) == 0);
    ut_check("U1e", "tick(11000) fire#2", interval_shot_tick(&g_s, 11000) == 1);
    ut_check("U1f", "tick(21000) fire#3", interval_shot_tick(&g_s, 21000) == 1);
    ut_check("U1g", "sched DONE", g_s.sched == IVS_SCHED_DONE);
    ut_check("U1h", "tick(99999) no extra", interval_shot_tick(&g_s, 99999) == 0);
    ut_check("U1i", "shots_fired==3", g_s.shots_fired == 3 && g_nfires == 3);
    ut_check("U1j", "fires at 1000/11000/21000",
             g_nfires == 3 && g_fires[0] == 1000 && g_fires[1] == 11000 && g_fires[2] == 21000);

    /* U2: start=0（测试注入）→ 期望 0/10000/20000 */
    interval_shot_init(&g_s);
    (void)interval_shot_set_opt(&g_s, IVS_ROW_INTERVAL, 3);
    (void)interval_shot_set_opt(&g_s, IVS_ROW_SHOTS, 2);
    g_s.start_s = 0;   /* 测试注入（选项表最小 1秒；直接注入 0 边界） */
    fires_reset();
    (void)interval_shot_sched_start(&g_s, 0);
    ut_check("U2a", "tick(0) fire#1@0", interval_shot_tick(&g_s, 0) == 1);
    ut_check("U2b", "tick(10000) fire#2@10000", interval_shot_tick(&g_s, 10000) == 1);
    ut_check("U2c", "tick(20000) fire#3@20000", interval_shot_tick(&g_s, 20000) == 1);
    ut_check("U2d", "fires at 0/10000/20000",
             g_nfires == 3 && g_fires[0] == 0 && g_fires[1] == 10000 && g_fires[2] == 20000);

    /* U3: 预计时间计算（任务书口径 间隔×次数 / 参照口径 (次数-1)×间隔） */
    interval_shot_init(&g_s);
    (void)interval_shot_set_opt(&g_s, IVS_ROW_INTERVAL, 1);  /* 3秒 */
    (void)interval_shot_set_opt(&g_s, IVS_ROW_SHOTS, 5);     /* 30 */
    interval_shot_est_text(&g_s, est, sizeof est);
    ut_check("U3a", "est 3s×30=0时01分30秒(任务书)", strcmp(est, "0时01分30秒") == 0);
    g_s.est_mode = 1;
    interval_shot_est_text(&g_s, est, sizeof est);
    ut_check("U3b", "est (30-1)×3s=0时01分27秒(参照301)", strcmp(est, "0时01分27秒") == 0);
    g_s.est_mode = 0;
    (void)interval_shot_set_opt(&g_s, IVS_ROW_INTERVAL, 3);  /* 10秒 */
    (void)interval_shot_set_opt(&g_s, IVS_ROW_SHOTS, 2);     /* 3 */
    interval_shot_est_text(&g_s, est, sizeof est);
    ut_check("U3c", "est 10s×3=0时00分30秒", strcmp(est, "0时00分30秒") == 0);

    /* U4: 边界（0 值 fail-closed） */
    interval_shot_init(&g_s);
    g_s.interval_s = 0;   /* 测试注入 */
    interval_shot_est_text(&g_s, est, sizeof est);
    ut_check("U4a", "est interval=0 -> 0时00分00秒", strcmp(est, "0时00分00秒") == 0);
    ut_check("U4b", "sched_start reject(interval=0)",
             interval_shot_sched_start(&g_s, 0) == IVS_ERR_ARG);
    g_s.interval_s = 3; g_s.shots = 0;
    ut_check("U4c", "sched_start reject(shots=0)",
             interval_shot_sched_start(&g_s, 0) == IVS_ERR_ARG);
    ut_check("U4d", "values fail-closed: set_opt 越界拒",
             interval_shot_set_opt(&g_s, IVS_ROW_SHOTS, 99) == IVS_ERR_ARG);

    /* U5: 溢出钳位（86400s×999 > 999:59:59 → 钳位；u64 乘法不回绕） */
    interval_shot_init(&g_s);
    g_s.interval_s = 86400; g_s.shots = 999;
    interval_shot_est_text(&g_s, est, sizeof est);
    ut_check("U5a", "est 86400s×999 clamp -> 999时59分59秒", strcmp(est, "999时59分59秒") == 0);
    g_s.shots = 999999;
    interval_shot_est_text(&g_s, est, sizeof est);
    ut_check("U5b", "est 86400s×999999 u64 no-wrap -> clamp", strcmp(est, "999时59分59秒") == 0);
    g_s.shots = 30; g_s.interval_s = 3;
    interval_shot_est_text(&g_s, est, sizeof est);
    ut_check("U5c", "est back to 0时01分30秒", strcmp(est, "0时01分30秒") == 0);

    /* U6: 拍摄间隔优先 开/关（shot_busy=15000 模拟曝光>间隔） */
    interval_shot_init(&g_s);
    (void)interval_shot_set_opt(&g_s, IVS_ROW_INTERVAL, 3);  /* 10秒 */
    (void)interval_shot_set_opt(&g_s, IVS_ROW_SHOTS, 2);     /* 3 */
    g_s.start_s = 0;
    g_s.shot_busy_ms = 15000;
    g_s.prio = 0;   /* 关：忙则推迟（间隔延长）→ 0/15000/30000 */
    fires_reset();
    (void)interval_shot_sched_start(&g_s, 0);
    (void)interval_shot_tick(&g_s, 0);
    (void)interval_shot_tick(&g_s, 10000);
    (void)interval_shot_tick(&g_s, 15000);
    (void)interval_shot_tick(&g_s, 25000);
    (void)interval_shot_tick(&g_s, 30000);
    ut_check("U6a", "prio=off defer fires 0/15000/30000",
             g_nfires == 3 && g_fires[0] == 0 && g_fires[1] == 15000 && g_fires[2] == 30000);
    ut_check("U6b", "prio=off ev_skip>=1", g_s.ev_skip >= 1);
    interval_shot_init(&g_s);
    (void)interval_shot_set_opt(&g_s, IVS_ROW_INTERVAL, 3);
    (void)interval_shot_set_opt(&g_s, IVS_ROW_SHOTS, 2);
    g_s.start_s = 0;
    g_s.shot_busy_ms = 15000;
    g_s.prio = 1;   /* 开：网格到点必发 → 0/10000/20000 */
    fires_reset();
    (void)interval_shot_sched_start(&g_s, 0);
    (void)interval_shot_tick(&g_s, 0);
    (void)interval_shot_tick(&g_s, 10000);
    (void)interval_shot_tick(&g_s, 20000);
    ut_check("U6c", "prio=on grid fires 0/10000/20000",
             g_nfires == 3 && g_fires[0] == 0 && g_fires[1] == 10000 && g_fires[2] == 20000);
    ut_check("U6d", "prio=on ev_skip==0", g_s.ev_skip == 0);

    /* U7: B10 冷却 fail-closed（弹层点选 ENTER 语义一次一发） */
    interval_shot_init(&g_s);
    g_clock = 1000000;
    (void)interval_shot_tap(&g_s, 320, IVS_ROW_TOP + 26, g_clock);      /* 开弹层 */
    ut_check("U7a", "select@t ret=opt id",
             interval_shot_tap(&g_s, IVS_POP_BAR_X + 200, IVS_POP_ROW_TOP + 24, g_clock) >= 0);
    (void)interval_shot_tap(&g_s, 320, IVS_ROW_TOP + 26, g_clock + 350); /* 再开弹层 */
    ut_check("U7b", "select@t+100ms reject -4 (B10)",
             interval_shot_tap(&g_s, IVS_POP_BAR_X + 200,
                               IVS_POP_ROW_TOP + IVS_POP_ROW_PITCH + 24,
                               g_clock + 100) == IVS_ERR_COOLDOWN);
    ut_check("U7c", "fail-closed: 值未迁移", g_s.values[IVS_ROW_ENABLE] == 0);
    ut_check("U7d", "弹层仍开（拒发状态不动）", g_s.popup == IVS_ROW_ENABLE);

    fprintf(logf, "\nSUMMARY unit-tests: %s\n", ut_ok ? "ALL PASS" : "HAS FAIL");
    fclose(logf);
    printf("preview_r7: done -> %s (unit-tests %s)\n", dir, ut_ok ? "ALL PASS" : "HAS FAIL");
    return ut_ok ? 0 : 1;
}
