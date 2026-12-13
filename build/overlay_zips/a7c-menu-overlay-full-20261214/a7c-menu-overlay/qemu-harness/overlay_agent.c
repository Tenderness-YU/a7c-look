/* overlay_agent.c — A7C QEMU guest 叠层 agent（兼作 init，静态链接）
 *
 * 职责：
 *  1. 挂载 proc/sys/devtmpfs 后进入叠层服务循环（Mode S：独立运行叠层渲染核）；
 *  2. 叠层渲染到 /dev/mem 固定物理窗（0x28000000，位于 memrsv=512M@0x20000000:uc 内，
 *     与 ui-observe 的 UI surface 同域），按 libuiobserve 同款捕获协议发布
 *     UI_CAPTURE_META/PAGE/READY 行（write(2)→/dev/kmsg→串口），供主机侧
 *     QMP pmemsave 取帧——即「叠层运行截图」的真实 QEMU 链路；
 *  3. 从 /dev/ttyAM0 读命令（触摸注入模拟 + 按键注入）：tap/swipe=触摸坐标注入，
 *     up/down/left/right/enter/wheel=按键注入；每次动作后重绘并发新帧 + OVL_STATE 回执。
 *
 * 红线自查：不连真实相机；不写 a7c-qemu 仓库文件；捕获协议与 camera.py 兼容。
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <termios.h>
#include <unistd.h>

#include <sys/utsname.h>
#include <time.h>

#include "menu_types.h"
#include "overlay_render.h"
#include "fn_grid.h"
#include "my_menu.h"
#include "confirm_touch.h"
#include "look_entry.h"
#include "interval_shot.h"

/* ===== glibc 静态启动内核版本门禁绕过（QEMU 环境适配；不改菜单/渲染语义） =====
 *
 * buildroot 2020.08-1 的 glibc 2.31 静态 crt1 在 __libc_start_main 里调
 * _dl_discover_osversion()（dl-sysdep.o，内部经 __uname 解析 utsname.release
 * 为 LINUX_VERSION_CODE），要求 ≥ 0x00040900（4.9.0），否则
 * __libc_fatal("FATAL: kernel too old") → abort（udf @0x10354）。
 * Sony 3.0.27_nl-rt106 解析得 0x0003001B < 0x00040900 → 3/3 确定性崩，
 * 发生在 exec /init 之后、main() 之前（见 evidence/qemu-r1r2/serial-attempt*.log）。
 *
 * 修复：build.sh 链接期 -Wl,--wrap=__uname —— dl-sysdep.o 的 __uname 未定义
 * 引用被改指到本 __wrap___uname：真实 uname 照常执行（对业务语义零影响），
 * 仅把 release 字段改写为 "4.9.1"（恰好高于门限 4.9.0，且不诱发任何
 * ≥5.x 才有的 time64/新 syscall 路径；glibc 2.31 本身无此类路径）。
 * glibc 正常启动机制（TLS 设置、栈金丝雀、auxv 解析、stdio 初始化）全部保留，
 * 远比自定义 _start/freestanding 安全。该 shim 只在 glibc 启动期版本探测时生效。
 */
extern int __real___uname(struct utsname *u);

int __wrap___uname(struct utsname *u)
{
    int r = __real___uname(u);
    if (r == 0) {
        /* release[65]；只覆盖 "a.b.c" 前缀，_dl_discover_osversion 只解析前 3 段 */
        memcpy(u->release, "4.9.1", 6);
    }
    return r;
}

#define PHYS_BASE   0x28000000u
#define FRAME_BYTES (640 * 480 * 2)

static unsigned char rgb[640 * 480 * 3];
static unsigned char *window4444;
static uint64_t frame_no = 0;
static menu_state_t state;

/* ---- 批2 集成：R3 Fn 宫格 / R4 我的菜单（与菜单叠层同帧缓冲，按 mode 路由渲染） ---- */
#define OVL_MODE_MENU   0
#define OVL_MODE_FN     1
#define OVL_MODE_MYMENU 2
#define OVL_MODE_LOOK   3   /* 批3 R5 LOOK 浮层（接线后启用） */
#define OVL_MODE_CONFIRM 4  /* 批3 R6 原生确认框触控 */
#define OVL_MODE_IVS    5   /* 批3 R7 间隔拍摄（接线后启用） */
static int ovl_mode = OVL_MODE_MENU;
static fn_grid_state_t fn_s;
static my_menu_state_t mm_s;
/* ---- 批3 R5/R6/R7：LOOK 浮层 / 确认框 / 间隔拍摄状态（同帧缓冲路由） ---- */
static look_entry_state_t lk_s;
static int last_lk_ret = 0;
static confirm_touch_state_t ct_s;
static int last_ct_ret = 0;
static interval_shot_state_t ivs_s;
static int last_ivs_ret = 0;

/* Fn 派发逻辑时钟地板（QEMU 确定性口径）：相邻 fn 命令的 now_ms 基点至少间隔
 * FN_CLOCK_SPACING_MS=1500ms（> 单 tap 内部最大推进 2 路径键×350 + ENTER×350 = 1050ms，
 * 再留 B10 300ms 冷却余量），保证 12 格逐格走查的键派发不受串口/TCG 真实耗时抖动影响；
 * B10 拒发分支用 fn_key/fn_tap 的显式时间戳入参（`<name> <now_ms>`）确定性复现。
 * 实机侧为真实 OSAL 时钟，本地板只存在于 harness。 */
static uint64_t now_ms_mono(void);
#define FN_CLOCK_SPACING_MS 1500ull
static uint64_t fn_clock_floor = 0;
static int last_fn_ret = 0;

static uint64_t fn_clock_next(void)
{
    uint64_t t = now_ms_mono();
    if (t < fn_clock_floor) t = fn_clock_floor;
    fn_clock_floor = t + FN_CLOCK_SPACING_MS;
    return t;
}

static unsigned long long vm_hwm_kb(void)
{
    /* 进程内存峰值（QEMU guest 内测量，/proc/self/status VmHWM） */
    FILE *f = fopen("/proc/self/status", "r");
    char line[128];
    unsigned long long kb = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "VmHWM: %llu", &kb) == 1) break;
    fclose(f);
    return kb;
}

static uint64_t now_ms_mono(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ull + (uint64_t)(ts.tv_nsec / 1000000);
}

static void klog(const char *line, int len)
{
    while (len > 0) {
        ssize_t n = write(2, line, (size_t)len);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return;
        line += n; len -= (int)n;
    }
}

static uint64_t fnv1a64(const unsigned char *p, size_t n)
{
    uint64_t v = 0xcbf29ce484222325ULL;
    size_t i;
    for (i = 0; i < n; ++i) v = (v ^ p[i]) * 0x100000001b3ULL;
    return v;
}

static void publish_frame(void)
{
    char line[512];
    int len, i;
    uint64_t fp;
    unsigned segs = FRAME_BYTES / 4096;

    if (ovl_mode == OVL_MODE_FN)       fn_grid_render(&fn_s, rgb);
    else if (ovl_mode == OVL_MODE_MYMENU) {
        /* my_menu_perf_record 同口径：harness 采样 now_ms 传入（模块无时钟） */
        unsigned t0 = (unsigned)now_ms_mono(), t1;
        my_menu_render(&mm_s, rgb);
        t1 = (unsigned)now_ms_mono();
        my_menu_perf_record(t0, t1);
    }
    else if (ovl_mode == OVL_MODE_CONFIRM) confirm_touch_render(&ct_s, rgb);
    else if (ovl_mode == OVL_MODE_LOOK)    look_entry_render(&lk_s, rgb);
    else if (ovl_mode == OVL_MODE_IVS)     interval_shot_render(&ivs_s, rgb);
    else                               ov_render(rgb, &state);
    ov_rgb888_to_rgba4444(rgb, window4444);
    /* 指纹必须在帧写入 window 之后计算：描述随 META 发布的这一帧本身 */
    fp = fnv1a64(window4444, FRAME_BYTES);

    ++frame_no;
    len = snprintf(line, sizeof line,
        "UI_CAPTURE_META {\"frame\":%llu,\"record_index\":0,\"bitmap\":%u,"
        "\"source_physical\":%u,\"width\":640,\"height\":480,\"format\":1,\"bpp\":2,"
        "\"stride\":1280,\"byte_length\":%u,\"segments\":%u,"
        "\"fingerprint_fnv1a64\":\"%016llx\",\"committed_menu_frame\":false}\n",
        (unsigned long long)frame_no, PHYS_BASE, PHYS_BASE,
        (unsigned)FRAME_BYTES, segs, (unsigned long long)fp);
    klog(line, len);
    for (i = 0; i < (int)segs; ++i) {
        len = snprintf(line, sizeof line,
            "UI_CAPTURE_PAGE {\"frame\":%llu,\"index\":%d,\"physical\":%u,"
            "\"capture_offset\":%d,\"length\":4096}\n",
            (unsigned long long)frame_no, i, PHYS_BASE + i * 4096, i * 4096);
        klog(line, len);
    }
    len = snprintf(line, sizeof line,
        "UI_CAPTURE_READY {\"frame\":%llu,\"segments\":%u}\n",
        (unsigned long long)frame_no, segs);
    klog(line, len);
}

static void report_state(const char *verb)
{
    char line[768];
    int n, num, den;

    /* R3 Fn 宫格模式回执（OVL_STATE 同前缀，帧 JSON 同名落盘口径不变） */
    if (ovl_mode == OVL_MODE_FN) {
        n = snprintf(line, sizeof line,
            "OVL_STATE {\"verb\":\"%s\",\"mode\":\"fn\",\"cursor\":%d,\"title_idx\":%d,"
            "\"subpage\":%d,\"fn_open\":%d,\"real_slot\":%d,\"ev_fn_tap\":%u,"
            "\"ev_key_dispatched\":%u,\"ev_subpage\":%u,\"ev_action\":%u,"
            "\"dispatch_count\":%u,\"fn_ret\":%d,\"last_event\":\"%s\"}\n",
            verb, fn_s.cursor, fn_s.title_idx, fn_s.subpage, fn_s.fn_open,
            fn_s.real_slot, fn_s.ev_fn_tap, fn_s.ev_key_dispatched,
            fn_s.ev_subpage, fn_s.ev_action, fn_dispatch_count(), last_fn_ret,
            fn_s.last_event);
        klog(line, n);
        return;
    }
    /* R4 我的菜单模式回执 */
    if (ovl_mode == OVL_MODE_MYMENU) {
        static const char *const mm_mode_names[] =
            { "LIST", "ADD_PICKER", "POSITION", "SETTINGS" };
        n = snprintf(line, sizeof line,
            "OVL_STATE {\"verb\":\"%s\",\"mode\":\"mymenu\",\"tab\":%d,"
            "\"mm_mode\":\"%s\",\"page\":%d,\"cat\":%d,\"row\":%d,\"list_sel\":%d,"
            "\"pos_sel\":%d,\"items\":[%d,%d],\"show\":%d,\"ev_total\":%u,"
            "\"ev_add\":%u,\"ev_move\":%u,\"ev_toggle\":%u,\"ev_tab_switch\":%u,"
            "\"render_calls\":%u,\"render_avg_ms\":%.2f,"
            "\"last_event\":\"%s\"}\n",
            verb, mm_s.tab,
            (mm_s.mode >= 0 && mm_s.mode <= 3) ? mm_mode_names[mm_s.mode] : "?",
            mm_s.page, mm_s.cat, mm_s.row, mm_s.list_sel, mm_s.pos_sel,
            mm_s.item_count[0], mm_s.item_count[1], mm_s.show_from_my_menu,
            mm_s.ev_total, mm_s.ev_add, mm_s.ev_move, mm_s.ev_toggle,
            mm_s.ev_tab_switch,
            my_menu_perf()->calls,
            my_menu_perf()->calls ?
                my_menu_perf()->total_ms * 1.0 / my_menu_perf()->calls : 0.0,
            mm_s.last_event);
        klog(line, n);
        return;
    }

    /* 批3 R7 间隔拍摄模式回执（OVL_STATE 字段名=interval_shot_state_t 成员） */
    if (ovl_mode == OVL_MODE_IVS) {
        char est[48];
        interval_shot_est_text(&ivs_s, est, sizeof est);
        n = snprintf(line, sizeof line,
            "OVL_STATE {\"verb\":\"%s\",\"mode\":\"ivs\",\"visible\":%d,\"page\":%d,"
            "\"cursor\":%d,\"popup\":%d,\"popup_cursor\":%d,\"interval_s\":%u,"
            "\"start_s\":%u,\"shots\":%u,\"prio\":%d,\"est_mode\":%d,\"sched\":%d,"
            "\"shots_fired\":%u,\"ev_open\":%u,\"ev_row\":%u,\"ev_popup\":%u,"
            "\"ev_select\":%u,\"ev_calc\":%u,\"ev_page\":%u,\"ev_close\":%u,"
            "\"ev_miss\":%u,\"ev_shutter\":%u,\"ev_skip\":%u,"
            "\"ev_sched_start\":%u,\"ev_sched_stop\":%u,"
            "\"ivs_ret\":%d,\"est\":\"%s\",\"last_event\":\"%s\"}\n",
            verb, ivs_s.visible, ivs_s.page, ivs_s.cursor, ivs_s.popup,
            ivs_s.popup_cursor, ivs_s.interval_s, ivs_s.start_s, ivs_s.shots,
            ivs_s.prio, ivs_s.est_mode, ivs_s.sched, ivs_s.shots_fired,
            ivs_s.ev_open, ivs_s.ev_row, ivs_s.ev_popup, ivs_s.ev_select,
            ivs_s.ev_calc, ivs_s.ev_page, ivs_s.ev_close, ivs_s.ev_miss,
            ivs_s.ev_shutter, ivs_s.ev_skip, ivs_s.ev_sched_start, ivs_s.ev_sched_stop,
            last_ivs_ret, est, ivs_s.last_event);
        klog(line, n);
        return;
    }

    /* 批3 R5 LOOK 浮层模式回执（OVL_STATE 字段名=look_entry_state_t 成员） */
    if (ovl_mode == OVL_MODE_LOOK) {
        n = snprintf(line, sizeof line,
            "OVL_STATE {\"verb\":\"%s\",\"mode\":\"look\",\"visible\":%d,\"scene\":%d,"
            "\"cursor\":%d,\"n_slots\":%d,\"sel\":%d,\"page\":%d,\"strength\":%d,"
            "\"ev_open\":%u,\"ev_select\":%u,\"ev_close\":%u,\"ev_dispatch\":%u,"
            "\"ev_page\":%u,\"ev_strength\":%u,\"ev_miss\":%u,\"apply_count\":%u,"
            "\"look_ret\":%d,\"last_event\":\"%s\"}\n",
            verb, lk_s.visible, lk_s.scene, lk_s.cursor, lk_s.n_slots, lk_s.sel,
            lk_s.page, lk_s.strength, lk_s.ev_open, lk_s.ev_select, lk_s.ev_close,
            lk_s.ev_dispatch, lk_s.ev_page, lk_s.ev_strength, lk_s.ev_miss,
            look_entry_apply_count(), last_lk_ret, lk_s.last_event);
        klog(line, n);
        return;
    }

    /* 批3 R6 确认框模式回执（OVL_STATE 字段名=confirm_touch_state_t 成员，零改名平移） */
    if (ovl_mode == OVL_MODE_CONFIRM) {
        static const char *const btn_names[] = { "NONE", "OK", "CANCEL" };
        static const char *const focus_names[] = { "NONE", "OK", "CANCEL" };
        n = snprintf(line, sizeof line,
            "OVL_STATE {\"verb\":\"%s\",\"mode\":\"confirm\",\"visible\":%d,\"kind\":%d,"
            "\"focus\":\"%s\",\"button_hit\":\"%s\",\"ev_open\":%u,\"ev_enter\":%u,"
            "\"ev_menu\":%u,\"ev_miss\":%u,\"enter_dispatched\":%u,\"menu_dispatched\":%u,"
            "\"ev_close\":%u,\"ev_deny\":%u,\"ev_cooldown\":%u,\"ev_oneshot\":%u,"
            "\"consumed\":%d,\"ct_ret\":%d,\"last_event\":\"%s\"}\n",
            verb, ct_s.visible, ct_s.kind,
            (ct_s.focus >= 0 && ct_s.focus <= 2) ? focus_names[ct_s.focus] : "?",
            (ct_s.button_hit >= 0 && ct_s.button_hit <= 2) ? btn_names[ct_s.button_hit] : "?",
            ct_s.ev_open, ct_s.ev_enter, ct_s.ev_menu, ct_s.ev_miss,
            ct_s.enter_dispatched, ct_s.menu_dispatched, ct_s.ev_close,
            ct_s.ev_deny, ct_s.ev_cooldown, ct_s.ev_oneshot,
            ct_s.consumed, last_ct_ret, ct_s.last_event);
        klog(line, n);
        return;
    }

    menu_page_screen_index(&state, &num, &den);
    n = snprintf(line, sizeof line,
        "OVL_STATE {\"verb\":\"%s\",\"visible\":%d,\"category\":%d,\"category_name\":\"%s\","
        "\"subtab\":%d,\"subtab_name\":\"%s\",\"depth\":%d,\"cursor\":%d,\"scroll\":%d,"
        "\"page_num\":%d,\"page_den\":%d,\"enter_dispatched\":%u,\"navigate\":%u,"
        "\"category_switch\":%u,\"subtab_switch\":%u,\"row_select\":%u,\"scroll_steps\":%u,"
        "\"menu_close\":%u,\"back\":%u,\"last_event\":\"%s\"}\n",
        verb, state.visible, state.category, g_menu[state.category].crumb_name,
        state.subtab, menu_current_page(&state)->name, state.depth,
        menu_page_cursor(&state), menu_page_first_visible(&state),
        num, den, state.ev_enter_dispatched, state.ev_navigate,
        state.ev_category_switch, state.ev_subtab_switch, state.ev_row_select,
        state.ev_scroll_steps, state.ev_menu_close, state.ev_back, state.last_event);
    klog(line, n);
}

static int handle_line(char *cmd)
{
    menu_action_t act;
    memset(&act, 0, sizeof act);
    if (!strcmp(cmd, "quit")) return 1;
    if (!strcmp(cmd, "snapshot")) { publish_frame(); report_state("snapshot"); return 0; }
    if (!strcmp(cmd, "state")) { report_state("state"); return 0; }

    /* ===== 批2 R3：Fn 12 宫格（fn_open/fn_close/fn_tap/fn_key/fn_state） ===== */
    if (!strcmp(cmd, "fn_open")) {
        ovl_mode = OVL_MODE_FN;
        fn_grid_init(&fn_s);              /* 129 设计转录 12 格，cursor=0，Fn 开 */
        fn_s.now_ms = fn_clock_next();
        last_fn_ret = 0;
        publish_frame(); report_state("fn_open"); return 0;
    }
    if (!strcmp(cmd, "fn_close")) {
        ovl_mode = OVL_MODE_FN;
        fn_s.now_ms = fn_clock_next();
        fn_grid_set_open(&fn_s, 0);
        last_fn_ret = 0;
        publish_frame(); report_state("fn_close"); return 0;
    }
    if (!strncmp(cmd, "fn_tap ", 7)) {
        /* fn_tap x y [now_ms] — 显式 now_ms 供 B10 冷却分支确定性验证（缺省走时钟地板） */
        int x = 0, y = 0;
        unsigned long long ts = 0;
        int narg = sscanf(cmd + 7, "%d %d %llu", &x, &y, &ts);
        ovl_mode = OVL_MODE_FN;
        fn_s.now_ms = (narg >= 3) ? ts : fn_clock_next();
        last_fn_ret = fn_grid_tap(&fn_s, x, y);   /* 命中→BFS→逐键派发（B10 冷却内建） */
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strncmp(cmd, "fn_key ", 7)) {
        /* 逐键派发（严禁批量；一次一发，B10 冷却 fail-closed）。
         * 语法：fn_key <name> [now_ms]；显式 now_ms 用于确定性复现拒发分支。 */
        uint32_t k = 0;
        unsigned long long ts = 0;
        char kn[16];
        int narg = sscanf(cmd + 7, "%15s %llu", kn, &ts);
        if (!strcmp(kn, "up")) k = FN_KEY_TACT_UP;
        else if (!strcmp(kn, "down")) k = FN_KEY_TACT_DOWN;
        else if (!strcmp(kn, "left")) k = FN_KEY_TACT_LEFT;
        else if (!strcmp(kn, "right")) k = FN_KEY_TACT_RIGHT;
        else if (!strcmp(kn, "enter")) k = FN_KEY_TACT_ENTER;
        else if (!strcmp(kn, "menu")) k = FN_KEY_TACT_MENU;
        else { report_state("fn_key-unknown"); return 0; }
        ovl_mode = OVL_MODE_FN;
        fn_s.now_ms = (narg >= 2) ? ts : fn_clock_next();
        last_fn_ret = fn_dispatch_key(k, fn_s.now_ms);
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strcmp(cmd, "fn_state")) {
        ovl_mode = OVL_MODE_FN;
        report_state("fn_state"); return 0;
    }

    /* ===== 批2 R4：我的菜单（mymenu_open/mm_tap/mm_page/mm_add/mm_pos/
     *        mm_toggle/mm_tab/mm_del/mm_back/mm_state） ===== */
    if (!strcmp(cmd, "mymenu_open")) {
        ovl_mode = OVL_MODE_MYMENU;
        my_menu_init(&mm_s);
        mm_node_bind(mm_node_api_mock(), 0);
        publish_frame(); report_state("mymenu_open"); return 0;
    }
    if (!strncmp(cmd, "mm_tap ", 7)) {
        int x = 0, y = 0;
        sscanf(cmd + 7, "%d %d", &x, &y);
        ovl_mode = OVL_MODE_MYMENU;
        my_menu_tap(&mm_s, x, y);
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strncmp(cmd, "mm_page ", 8)) {
        ovl_mode = OVL_MODE_MYMENU;
        if (!strcmp(cmd + 8, "next")) my_menu_page_next(&mm_s);
        else if (!strcmp(cmd + 8, "prev")) my_menu_page_prev(&mm_s);
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strcmp(cmd, "mm_add")) {
        ovl_mode = OVL_MODE_MYMENU;
        my_menu_add(&mm_s);
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strncmp(cmd, "mm_pos", 6)) {
        /* 排序入口：`mm_pos` 裸命令 = 点 LIST「选择位置」行（行1，中心 y=43+53+26=122，
         * my_menu.c LIST 分支 index1：无选中则首项→POSITION，与走查表-R4 w10 期望一致）；
         * `mm_pos <1..6>` = 直接放置到该位置（my_menu_move）。 */
        int pos = 0;
        ovl_mode = OVL_MODE_MYMENU;
        if (sscanf(cmd + 6, "%d", &pos) == 1 && pos >= 1 && pos <= 6)
            my_menu_move(&mm_s, pos);
        else
            my_menu_tap(&mm_s, 300, 43 + 53 * 1 + 26);
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strcmp(cmd, "mm_toggle")) {
        ovl_mode = OVL_MODE_MYMENU;
        my_menu_toggle(&mm_s);
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strncmp(cmd, "mm_tab ", 7)) {
        int t = 0;
        sscanf(cmd + 7, "%d", &t);
        ovl_mode = OVL_MODE_MYMENU;
        my_menu_set_tab(&mm_s, t);
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strcmp(cmd, "mm_del")) {
        ovl_mode = OVL_MODE_MYMENU;
        my_menu_del(&mm_s);
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strcmp(cmd, "mm_back")) {
        ovl_mode = OVL_MODE_MYMENU;
        my_menu_back(&mm_s);
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strcmp(cmd, "mm_state")) {
        ovl_mode = OVL_MODE_MYMENU;
        report_state("mm_state"); return 0;
    }
    if (!strncmp(cmd, "mm_perf_sweep", 13)) {
        /* 54 页全量分页渲染性能自检（QEMU guest 内测量）：
         * 逐页渲染 rounds 遍，逐页记账 my_menu_perf_record；完毕打印 MM_PERF 行
         * （每页 min/avg/max + 总体 + VmHWM 内存峰值 kB），不发帧。 */
        int rounds = 10, r, p, saved_mode = ovl_mode;
        unsigned t0, t1;
        unsigned pmin[MM_PAGE_COUNT + 2], pmax[MM_PAGE_COUNT + 2];
        unsigned long long ptot[MM_PAGE_COUNT + 2];
        memset(pmin, 0, sizeof pmin);
        memset(pmax, 0, sizeof pmax);
        memset(ptot, 0, sizeof ptot);
        sscanf(cmd + 13, "%d", &rounds);
        if (rounds < 1) rounds = 1;
        if (rounds > 200) rounds = 200;
        ovl_mode = OVL_MODE_MYMENU;
        my_menu_open_picker(&mm_s);
        my_menu_perf_reset();
        for (r = 0; r < rounds; ++r) {
            for (p = 1; p <= MM_PAGE_COUNT; ++p) {
                mm_s.page = p;
                t0 = (unsigned)now_ms_mono();
                my_menu_render(&mm_s, rgb);
                t1 = (unsigned)now_ms_mono();
                my_menu_perf_record(t0, t1);
                if (pmin[p] == 0 || t1 - t0 < pmin[p]) pmin[p] = t1 - t0;
                if (t1 - t0 > pmax[p]) pmax[p] = t1 - t0;
                ptot[p] += t1 - t0;
            }
        }
        {
            char line[4096];
            int n = 0, len;
            const my_menu_perf_t *pf = my_menu_perf();
            unsigned gmin = (unsigned)-1, gmax = 0;
            unsigned long long gtot = 0;
            for (p = 1; p <= MM_PAGE_COUNT; ++p) {
                if (pmin[p] < gmin) gmin = pmin[p];
                if (pmax[p] > gmax) gmax = pmax[p];
                gtot += ptot[p];
            }
            len = snprintf(line, sizeof line,
                "MM_PERF {\"rounds\":%d,\"pages\":%d,\"rows_per_page\":%d,"
                "\"page_ms_min\":%u,\"page_ms_avg\":%.2f,\"page_ms_max\":%u,"
                "\"vm_hwm_kb\":%llu,\"calls\":%u,\"module_min\":%u,\"module_max\":%u}\n",
                rounds, MM_PAGE_COUNT, MM_ROWS_PER_PAGE,
                gmin, gtot / (double)((unsigned long long)rounds * MM_PAGE_COUNT), gmax,
                vm_hwm_kb(), pf->calls, pf->min_ms, pf->max_ms);
            if (len > 0) n += len;
            for (p = 1; p <= MM_PAGE_COUNT && n < (int)sizeof line - 96; ++p) {
                len = snprintf(line + n, sizeof line - (size_t)n,
                    "MM_PAGE_MS {\"page\":%d,\"min\":%u,\"avg\":%.2f,\"max\":%u}\n",
                    p, pmin[p], ptot[p] / (double)rounds, pmax[p]);
                if (len > 0) n += len;
            }
            klog(line, n);
        }
        ovl_mode = saved_mode;
        report_state("mm_perf_sweep"); return 0;
    }
    if (!strcmp(cmd, "mm_perf")) {
        /* 当前渲染记账 + 内存峰值快照（QEMU 内测量口径） */
        char line[512];
        const my_menu_perf_t *pf = my_menu_perf();
        int n = snprintf(line, sizeof line,
            "MM_PERF {\"vm_hwm_kb\":%llu,\"calls\":%u,\"last_ms\":%u,"
            "\"min_ms\":%u,\"avg_ms\":%.2f,\"max_ms\":%u,\"total_ms\":%llu}\n",
            vm_hwm_kb(), pf->calls, pf->last_ms, pf->min_ms,
            pf->calls ? pf->total_ms * 1.0 / pf->calls : 0.0,
            pf->max_ms, (unsigned long long)pf->total_ms);
        klog(line, n);
        report_state("mm_perf"); return 0;
    }

    /* ===== 批3 R7：间隔拍摄（ivs_open/ivs_tap/ivs_tick/ivs_sched/ivs_state）=====
     * 口径：功能页+选项弹层自绘；B64 单击=移动+ENTER+关闭；快门链 QEMU 不验
     * （调度 tick 为桩记账：ivs_shutter_fn 默认计数，实机注入真触发见
     *  docs/设计-R7间隔拍摄机制.md + work/r7-device-verify.md）。 */
    if (!strcmp(cmd, "ivs_open")) {
        ovl_mode = OVL_MODE_IVS;
        interval_shot_init(&ivs_s);       /* 301/306/307 设计转录行/值 */
        last_ivs_ret = 0;
        publish_frame(); report_state("ivs_open"); return 0;
    }
    if (!strncmp(cmd, "ivs_tap ", 8)) {
        /* ivs_tap x y [now_ms] — 行/弹层选项/翻页/关闭区命中 */
        int x = 0, y = 0;
        unsigned long long ts = 0;
        int narg = sscanf(cmd + 8, "%d %d %llu", &x, &y, &ts);
        ovl_mode = OVL_MODE_IVS;
        last_ivs_ret = interval_shot_tap(&ivs_s, x, y, (narg >= 3) ? ts : fn_clock_next());
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strncmp(cmd, "ivs_tick ", 9)) {
        /* ivs_tick <now_ms> — 调度状态机桩 tick（到点调 ivs_shutter_fn 记账） */
        unsigned long long ts = 0;
        sscanf(cmd + 9, "%llu", &ts);
        ovl_mode = OVL_MODE_IVS;
        last_ivs_ret = interval_shot_tick(&ivs_s, ts);
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strncmp(cmd, "ivs_sched ", 10)) {
        /* ivs_sched <start|stop> [now_ms] */
        unsigned long long ts = 0;
        char op[16];
        int narg = sscanf(cmd + 10, "%15s %llu", op, &ts);
        ovl_mode = OVL_MODE_IVS;
        if (!strcmp(op, "start"))
            last_ivs_ret = interval_shot_sched_start(&ivs_s, (narg >= 2) ? ts : fn_clock_next());
        else if (!strcmp(op, "stop"))
            last_ivs_ret = interval_shot_sched_stop(&ivs_s, (narg >= 2) ? ts : fn_clock_next());
        else { report_state("ivs_sched-unknown"); return 0; }
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strcmp(cmd, "ivs_state")) {
        ovl_mode = OVL_MODE_IVS;
        report_state("ivs_state"); return 0;
    }

    /* ===== 批3 R5：LOOK 浮层（look_open/look_tap/look_apply/look_close/look_state）=====
     * 口径：入口命中→开浮层；点档→apply 桩切 LOOK（一次一发+B10 冷却+fail-closed）。
     * 实机链路=postMouseRelease 0x69D551C + cave 0x754E9D4 + write(0x7E5D) FD_APPLY
     * （look_entry.c 注释），QEMU/宿主纯记账不写机。 */
    if (!strncmp(cmd, "look_open ", 10) || !strcmp(cmd, "look_open")) {
        int scene = 0;
        sscanf(cmd + 9, "%d", &scene);
        ovl_mode = OVL_MODE_LOOK;
        look_entry_init(&lk_s);                 /* 入口场景（visible=0） */
        lk_s.scene = (scene == 1) ? LOOK_SCENE_FN : LOOK_SCENE_MENU;
        last_lk_ret = 0;
        publish_frame(); report_state("look_open"); return 0;
    }
    if (!strncmp(cmd, "look_tap ", 9)) {
        /* look_tap x y [now_ms] — 入口行开浮层/点档 apply/离开/翻页/强度条 */
        int x = 0, y = 0;
        unsigned long long ts = 0;
        int narg = sscanf(cmd + 9, "%d %d %llu", &x, &y, &ts);
        ovl_mode = OVL_MODE_LOOK;
        last_lk_ret = look_entry_tap(&lk_s, x, y, (narg >= 3) ? ts : fn_clock_next());
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strncmp(cmd, "look_apply ", 11)) {
        /* look_apply <slot> [now_ms] — 直接调 apply 桩（B10 冷却分支用显式 ts 复现） */
        int slot = 0;
        unsigned long long ts = 0;
        int narg = sscanf(cmd + 11, "%d %llu", &slot, &ts);
        ovl_mode = OVL_MODE_LOOK;
        last_lk_ret = look_entry_apply_slot(&lk_s, slot, (narg >= 2) ? ts : fn_clock_next());
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strcmp(cmd, "look_close")) {
        /* 「离开」按钮位（几何常量同 preview_r5：570,47）→ 关浮层（真实交互语义） */
        ovl_mode = OVL_MODE_LOOK;
        last_lk_ret = look_entry_tap(&lk_s, 570, 47, fn_clock_next());
        publish_frame(); report_state("look_close"); return 0;
    }
    if (!strcmp(cmd, "look_state")) {
        ovl_mode = OVL_MODE_LOOK;
        report_state("look_state"); return 0;
    }

    /* ===== 批3 R6：原生确认框触控（confirm_open/confirm_tap/confirm_key/
     *        confirm_close/confirm_state）=====
     * 口径：点确定=推 ENTER、点取消=推 MENU（确认语义零改写）；
     * 一次一发+B10 冷却+fail-closed 由 confirm_touch 内建（B53/B55/B63/B57–B65）。
     * now_ms 缺省走 fn 时钟地板（确定性），显式入参用于冷却/一次一发分支复现。 */
    if (!strncmp(cmd, "confirm_open ", 13)) {
        int kind = 0;
        sscanf(cmd + 13, "%d", &kind);
        ovl_mode = OVL_MODE_CONFIRM;
        confirm_touch_open(&ct_s, kind);   /* kind=1 格式化：只读观察态（拒派发） */
        last_ct_ret = 0;
        publish_frame(); report_state("confirm_open"); return 0;
    }
    if (!strncmp(cmd, "confirm_tap ", 12)) {
        /* confirm_tap x y [now_ms] */
        int x = 0, y = 0;
        unsigned long long ts = 0;
        int narg = sscanf(cmd + 12, "%d %d %llu", &x, &y, &ts);
        ovl_mode = OVL_MODE_CONFIRM;
        last_ct_ret = confirm_touch_tap(&ct_s, x, y,
            (narg >= 3) ? ts : fn_clock_next());
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strncmp(cmd, "confirm_key ", 12)) {
        /* confirm_key <enter|menu> [now_ms] — 按键与触控共用状态机（勿双发，B55/B63） */
        unsigned long long ts = 0;
        char kn[16];
        int narg = sscanf(cmd + 12, "%15s %llu", kn, &ts);
        int k = 0;
        if (!strcmp(kn, "enter")) k = (int)CT_KEY_TACT_ENTER;
        else if (!strcmp(kn, "menu")) k = (int)CT_KEY_TACT_MENU;
        else { report_state("confirm_key-unknown"); return 0; }
        ovl_mode = OVL_MODE_CONFIRM;
        last_ct_ret = confirm_touch_key(&ct_s, k, (narg >= 2) ? ts : fn_clock_next());
        publish_frame(); report_state(cmd); return 0;
    }
    if (!strcmp(cmd, "confirm_close")) {
        ovl_mode = OVL_MODE_CONFIRM;
        confirm_touch_close(&ct_s);
        last_ct_ret = 0;
        publish_frame(); report_state("confirm_close"); return 0;
    }
    if (!strcmp(cmd, "confirm_state")) {
        ovl_mode = OVL_MODE_CONFIRM;
        report_state("confirm_state"); return 0;
    }

    if (!strcmp(cmd, "menu")) act.type = ACT_MENU;
    else if (!strcmp(cmd, "back")) act.type = ACT_BACK;
    else if (!strcmp(cmd, "enter")) act.type = ACT_ENTER;
    else if (!strcmp(cmd, "up")) act.type = ACT_UP;
    else if (!strcmp(cmd, "down")) act.type = ACT_DOWN;
    else if (!strcmp(cmd, "left")) act.type = ACT_LEFT;
    else if (!strcmp(cmd, "right")) act.type = ACT_RIGHT;
    else if (!strcmp(cmd, "wheel_cw")) act.type = ACT_WHEEL_CW;
    else if (!strcmp(cmd, "wheel_ccw")) act.type = ACT_WHEEL_CCW;
    else if (!strcmp(cmd, "page")) act.type = ACT_PAGE_TURN;
    else if (!strncmp(cmd, "tap ", 4)) {
        act.type = ACT_TAP;
        sscanf(cmd + 4, "%d %d", &act.a, &act.b);
    } else if (!strncmp(cmd, "swipe ", 6)) {
        act.type = ACT_SWIPE;
        sscanf(cmd + 6, "%d %d %d %d", &act.a, &act.b, &act.c, &act.d);
    } else {
        report_state("unknown");
        return 0;
    }
    menu_apply(&state, &act);
    publish_frame();
    report_state(cmd);
    return 0;
}

static void setup_devs(void)
{
    mkdir("/proc", 0755);
    mkdir("/sys", 0755);
    mkdir("/dev", 0755);
    mount("proc", "/proc", "proc", 0, 0);
    mount("sysfs", "/sys", "sysfs", 0, 0);
    mount("devtmpfs", "/dev", "devtmpfs", 0, 0);
    if (access("/dev/mem", F_OK)) mknod("/dev/mem", S_IFCHR | 0600, makedev(1, 1));
    if (access("/dev/kmsg", F_OK)) mknod("/dev/kmsg", S_IFCHR | 0600, makedev(1, 11));
    if (access("/dev/ttyAM0", F_OK)) mknod("/dev/ttyAM0", S_IFCHR | 0600, makedev(204, 16));
}

int main(void)
{
    int fd_mem, fd_tty;
    struct termios tio;
    char cmd[256];
    unsigned clen = 0;

    klog("A7C_OVERLAY_BOOT\n", 17);
    setup_devs();

    fd_mem = open("/dev/mem", O_RDWR | O_SYNC);
    if (fd_mem < 0) { klog("OVL devmem fail\n", 16); return 1; }
    window4444 = mmap(NULL, FRAME_BYTES, PROT_READ | PROT_WRITE, MAP_SHARED, fd_mem, PHYS_BASE);
    if (window4444 == MAP_FAILED) { klog("OVL mmap fail\n", 14); return 1; }

    fd_tty = open("/dev/ttyAM0", O_RDWR | O_NOCTTY);
    if (fd_tty >= 0) {
        if (!tcgetattr(fd_tty, &tio)) {
            cfmakeraw(&tio);
            tcsetattr(fd_tty, TCSANOW, &tio);
        }
    }

    menu_state_init(&state);
    publish_frame();
    report_state("boot");

    if (fd_tty < 0) {
        klog("OVL tty fail\n", 13);
        for (;;) pause();
    }
    for (;;) {
        char byte;
        ssize_t n = read(fd_tty, &byte, 1);
        if (n < 0 && errno == EINTR) continue;
        if (n != 1) break;
        if (byte != '\n') {
            if (clen < sizeof cmd - 1) cmd[clen++] = byte;
            continue;
        }
        cmd[clen] = 0;
        clen = 0;
        if (handle_line(cmd)) break;
    }
    return 0;
}
