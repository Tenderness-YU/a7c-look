/* tools/preview_r6.c — R6「原生确认框触控」独立宿主预览驱动（自己的 main）
 * 工程: a7c-menu-overlay（批3 R6）
 * 产出: evidence/host-preview-r6/（*.ppm + states.log；PPM→PNG 由 tools/ppm2png.py）
 *
 * 编译/运行（WSL gcc；不经 build.sh，由 lead 集成期决定是否并线）：
 *   bash work/agent-B-r6-build.sh
 *   （内部：gcc -O2 -std=gnu99 -Wall -Isrc -o /tmp/preview_r6 tools/preview_r6.c src/confirm_touch.c）
 *
 * 本文件为【宿主侧】驱动，可用 stdio/文件 IO；src/confirm_touch.[ch] 保持 freestanding。
 * 时钟用确定性逻辑时钟（毫秒步进），与 B10 冷却判定一一对应，可复现。
 *
 * 场景（≥3 必选 + 观察 + 守卫 + 按键）：
 *   r6-1-confirm-full     确认框全景（确定/取消按钮几何，对照 392 量测表）
 *   r6-2-tap-ok-enter     点确定 → ENTER 记账帧
 *   r6-3-tap-cancel-menu  点取消 → MENU 记账帧
 *   r6-4a/4b-format-obs   格式化框只读观察渲染（拒派发记账，docs/观察-格式化确认框.md）
 *   r6-5-guards           守卫帧（B27 哨兵 miss / 空白 miss / 一次一发 B55/B63 / B10 冷却）
 *   r6-6-key-menu         按键与触控共用状态机（key MENU → MENU）
 */
#include "confirm_touch.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned char fb[CT_FB_W * CT_FB_H * 3];
static FILE *logf;
static int g_fails;

static const char *btn_name(int b)
{
    return b == CT_BTN_OK ? "OK" : b == CT_BTN_CANCEL ? "CANCEL" : "NONE";
}

static void state_dump(const char *tag, const confirm_touch_state_t *s)
{
    fprintf(logf,
            "STATE %s | visible=%d kind=%d focus=%d button_hit=%s "
            "ev_open=%u ev_enter=%u ev_menu=%u ev_miss=%u "
            "enter_dispatched=%u menu_dispatched=%u "
            "ev_close=%u ev_deny=%u ev_cooldown=%u ev_oneshot=%u consumed=%d "
            "last_dispatch_ms=%llu last_event=\"%s\"\n",
            tag, s->visible, s->kind, s->focus, btn_name(s->button_hit),
            s->ev_open, s->ev_enter, s->ev_menu, s->ev_miss,
            s->enter_dispatched, s->menu_dispatched,
            s->ev_close, s->ev_deny, s->ev_cooldown, s->ev_oneshot, s->consumed,
            (unsigned long long)s->last_dispatch_ms, s->last_event);
    fflush(logf);
}

static void save_ppm(const char *name, const confirm_touch_state_t *s)
{
    char path[600];
    FILE *f;
    confirm_touch_render(s, fb);
    snprintf(path, sizeof path, "%s/%s.ppm", getenv("R6_OUT") ? getenv("R6_OUT") : "evidence/host-preview-r6", name);
    f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6\n%d %d\n255\n", CT_FB_W, CT_FB_H);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
    fprintf(logf, "SHOT %s.ppm\n", name);
    state_dump(name, s);
}

static void act_log(const char *what, int ret, const confirm_touch_state_t *s)
{
    fprintf(logf, "ACT %s -> ret=%d (%s)\n", what, ret, s->last_event);
    fflush(logf);
}

static void verify(int cond, const char *what)
{
    fprintf(logf, "VERIFY %s ... %s\n", what, cond ? "PASS" : "FAIL");
    fflush(logf);
    if (!cond) g_fails++;
}

int main(int argc, char **argv)
{
    confirm_touch_state_t s;
    const char *dir = argc > 1 ? argv[1] : "evidence/host-preview-r6";
    char path[600];
    int ret;

    snprintf(path, sizeof path, "%s/states.log", dir);
    logf = fopen(path, "w");
    if (!logf) { perror(path); return 1; }
    setenv("R6_OUT", dir, 1);

    fprintf(logf, "# R6 confirm_touch host preview — states.log（逐景 OVL_STATE 逐字段记录）\n");
    fprintf(logf, "# 命中走查表: 点确定=ENTER / 点取消=MENU；QEMU 列「待 lead 回填」见 docs/走查表-R6.md\n");
    fprintf(logf, "# 按钮几何（392 量测=work/agent-B-r6-measure.py 输出）:\n");
    fprintf(logf, "#   CT_CANCEL rect=(%d,%d,%d,%d) center=(%d,%d) | 392「MENU取消」组 bbox x405..492 y438..469\n",
            CT_CANCEL_X, CT_BTN_Y, CT_CANCEL_W, CT_BTN_H,
            CT_CANCEL_X + CT_CANCEL_W / 2, CT_BTN_Y + CT_BTN_H / 2);
    fprintf(logf, "#   CT_OK rect=(%d,%d,%d,%d) center=(%d,%d) | 392「●OK」组 bbox x568..618 y441..466\n",
            CT_OK_X, CT_BTN_Y, CT_OK_W, CT_BTN_H,
            CT_OK_X + CT_OK_W / 2, CT_BTN_Y + CT_BTN_H / 2);
    fflush(logf);

    /* ---------- 几何自证（量测表一致性；392 组 bbox 必须落在按钮矩形内） ---------- */
    confirm_touch_init(&s);
    verify(confirm_touch_hit_test(&s, 593, 453) == CT_BTN_NONE, "hit_test closed -> NONE (fail-closed)");
    confirm_touch_open(&s, CT_KIND_GENERIC);
    verify(confirm_touch_hit_test(&s, 593, 453) == CT_BTN_OK,
           "hit_test(593,453)=OK （392「●OK」组中心 593,453.5 对齐）");
    verify(confirm_touch_hit_test(&s, 448, 453) == CT_BTN_CANCEL,
           "hit_test(448,453)=CANCEL （392「MENU取消」组中心 448.5,453.5 对齐）");
    verify(confirm_touch_hit_test(&s, 568, 453) == CT_BTN_OK &&
           confirm_touch_hit_test(&s, 618, 453) == CT_BTN_OK,
           "392 OK 组 bbox x568..618 全落在 CT_OK rect x548..637 内");
    verify(confirm_touch_hit_test(&s, 405, 453) == CT_BTN_CANCEL &&
           confirm_touch_hit_test(&s, 492, 453) == CT_BTN_CANCEL,
           "392 CANCEL 组 bbox x405..492 全落在 CT_CANCEL rect x404..493 内");
    verify(confirm_touch_hit_test(&s, 32767, 453) == CT_BTN_NONE &&
           confirm_touch_hit_test(&s, 593, 32767) == CT_BTN_NONE,
           "B27 哨兵 32767 一律 NONE");
    confirm_touch_close(&s);
    confirm_touch_init(&s);

    /* ---------- r6-1 确认框全景（确定/取消按钮几何） ---------- */
    fprintf(logf, "SCENE r6-1-confirm-full\n");
    confirm_touch_open(&s, CT_KIND_GENERIC);          /* 逻辑时钟 t=1000ms */
    act_log("confirm_open kind=0", CT_OK, &s);
    save_ppm("r6-1-confirm-full", &s);

    /* ---------- r6-2 点确定 → ENTER 记账帧 ---------- */
    fprintf(logf, "SCENE r6-2-tap-ok-enter\n");
    ret = confirm_touch_tap(&s, 593, 453, 1400);      /* 确定按钮位（392 ●OK 组中心） */
    act_log("confirm_tap 593 453 (OK)", ret, &s);
    verify(ret == CT_ACT_ENTER && s.enter_dispatched == 1 && s.ev_enter == 1,
           "点确定 -> ENTER（ev_enter/enter_dispatched 各 1，一次一发）");
    save_ppm("r6-2-tap-ok-enter", &s);

    /* ---------- r6-3 点取消 → MENU 记账帧 ---------- */
    fprintf(logf, "SCENE r6-3-tap-cancel-menu\n");
    confirm_touch_close(&s);
    confirm_touch_open(&s, CT_KIND_GENERIC);          /* t=2000 */
    ret = confirm_touch_tap(&s, 448, 453, 2500);      /* 取消按钮位（392 MENU取消组中心） */
    act_log("confirm_tap 448 453 (CANCEL)", ret, &s);
    verify(ret == CT_ACT_MENU && s.menu_dispatched == 1 && s.ev_menu == 1,
           "点取消 -> MENU（ev_menu/menu_dispatched 各 1）");
    verify(s.enter_dispatched == 1 && s.menu_dispatched == 1,
           "ENTER/MENU 各一次一发（B55/B63 双发计数不出现）");
    save_ppm("r6-3-tap-cancel-menu", &s);

    /* ---------- r6-4 格式化框只读观察（默认不动、不接管） ---------- */
    fprintf(logf, "SCENE r6-4a-format-observe\n");
    confirm_touch_close(&s);
    confirm_touch_open(&s, CT_KIND_FORMAT);           /* t=3000：只读观察态 */
    act_log("confirm_open kind=1 (format)", CT_OK, &s);
    save_ppm("r6-4a-format-observe", &s);
    fprintf(logf, "SCENE r6-4b-format-deny-taps\n");
    ret = confirm_touch_tap(&s, 593, 453, 3100);
    act_log("confirm_tap 593 453 (OK @format)", ret, &s);
    verify(ret == CT_ERR_READONLY && s.enter_dispatched == 1,
           "格式化观察态点确定 -> CT_ERR_READONLY 且 ENTER 派发计数不动");
    ret = confirm_touch_tap(&s, 448, 453, 3200);
    act_log("confirm_tap 448 453 (CANCEL @format)", ret, &s);
    verify(ret == CT_ERR_READONLY && s.menu_dispatched == 1 && s.ev_deny == 2,
           "格式化观察态点取消 -> CT_ERR_READONLY（ev_deny=2）");
    ret = confirm_touch_key(&s, (int)CT_KEY_TACT_ENTER, 3300);
    act_log("confirm_key ENTER @format", ret, &s);
    verify(ret == CT_ERR_READONLY && s.enter_dispatched == 1 && s.ev_deny == 3,
           "格式化观察态按键同样拒派发（共用状态机）");
    save_ppm("r6-4b-format-deny-taps", &s);

    /* ---------- r6-5 守卫（B27 / 空白 / 一次一发 B55/B63 / B10 冷却） ---------- */
    fprintf(logf, "SCENE r6-5-guards\n");
    confirm_touch_close(&s);
    confirm_touch_open(&s, CT_KIND_GENERIC);          /* t=4000 */
    ret = confirm_touch_tap(&s, 100, 100, 4100);
    act_log("confirm_tap 100 100 (blank)", ret, &s);
    verify(ret == CT_ACT_MISS && s.ev_miss == 1, "空白处 tap -> miss");
    ret = confirm_touch_tap(&s, 32767, 200, 4200);
    act_log("confirm_tap 32767 200 (B27)", ret, &s);
    verify(ret == CT_ACT_MISS && s.ev_miss == 2, "B27 哨兵 tap -> miss（一律 miss）");
    ret = confirm_touch_tap(&s, 593, 453, 4300);
    act_log("confirm_tap 593 453 (OK #2)", ret, &s);
    verify(ret == CT_ACT_ENTER, "第 2 次确认（新 open 后）点确定 -> ENTER");
    ret = confirm_touch_tap(&s, 593, 453, 4400);
    act_log("confirm_tap 593 453 (OK again)", ret, &s);
    verify(ret == CT_ERR_ONESHOT && s.ev_oneshot == 1,
           "同一次确认二次点按 -> CT_ERR_ONESHOT（B55/B63 防双发）");
    confirm_touch_close(&s);
    confirm_touch_open(&s, CT_KIND_GENERIC);          /* t=4500 */
    ret = confirm_touch_tap(&s, 593, 453, 4550);
    act_log("confirm_tap 593 453 (cooldown)", ret, &s);
    verify(ret == CT_ERR_COOLDOWN && s.ev_cooldown == 1,
           "距上次派发 250ms(<300ms) -> CT_ERR_COOLDOWN（B10）");
    ret = confirm_touch_tap(&s, 593, 453, 5000);
    act_log("confirm_tap 593 453 (after cooldown)", ret, &s);
    verify(ret == CT_ACT_ENTER, "冷却期外 tap -> ENTER");
    save_ppm("r6-5-guards", &s);

    /* ---------- r6-6 按键与触控共用状态机（key MENU / key ENTER） ---------- */
    fprintf(logf, "SCENE r6-6a-key-menu\n");
    confirm_touch_close(&s);
    confirm_touch_open(&s, CT_KIND_GENERIC);          /* t=5500 */
    ret = confirm_touch_key(&s, (int)CT_KEY_TACT_MENU, 5600);
    act_log("confirm_key MENU", ret, &s);
    verify(ret == CT_ACT_MENU && s.menu_dispatched == 2,
           "key MENU -> MENU（与 tap 共用状态机/冷却/一次一发）");
    ret = confirm_touch_key(&s, 0x123, 5700);
    act_log("confirm_key 0x123", ret, &s);
    verify(ret == CT_ERR_KEY, "未知键码 -> CT_ERR_KEY（fail-closed）");
    save_ppm("r6-6a-key-menu", &s);
    fprintf(logf, "SCENE r6-6b-key-enter\n");
    confirm_touch_close(&s);
    confirm_touch_open(&s, CT_KIND_GENERIC);          /* t=6000 */
    ret = confirm_touch_key(&s, (int)CT_KEY_TACT_ENTER, 6000);
    act_log("confirm_key ENTER", ret, &s);
    verify(ret == CT_ACT_ENTER && s.enter_dispatched == 4,
           "key ENTER -> ENTER（与 tap OK 同 ct_dispatch 单路径，勿双发）");
    save_ppm("r6-6b-key-enter", &s);

    fprintf(logf, "SUMMARY fails=%d (0=PASS) enter_dispatched=%u menu_dispatched=%u "
                  "ct_dispatch_count=%u\n",
            g_fails, s.enter_dispatched, s.menu_dispatched, ct_dispatch_count());
    fclose(logf);
    return g_fails ? 1 : 0;
}
