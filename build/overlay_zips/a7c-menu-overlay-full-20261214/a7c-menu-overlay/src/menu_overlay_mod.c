/* menu_overlay_mod.c — 仿 A7C II 菜单叠层 mlv2 .mod 入口（SMOD v2 ABI，A7C 一代 2.03）
 *
 * 职责边界（R1/R2）：叠层只负责导航与选中；键值修改沿用原厂路径
 * （B40 差值单键合成，不改参数语义）。
 *
 * 2.03 钩点/派发链（来源标注见 docs/钩点-2.03.md）：
 *   postMouseRelease 内层 0x69D551C（洞穴 0x754F800..0x7550000，B21/B28/B29 纪律）
 *   getMousePosInFramebuffer 0x69D430D（32767=无效哨兵，B27 起点过滤）
 *   键合成：op_new(16) PLT 0x064C5C44（ARM 态勿 +1，B30/B33）
 *           Event ctor 0x06C5D2E9 (key, type=4, flag=1)（B56 唯一有效形）
 *           EventManager::push 0x06C5E895(mgr, ev, 1)；g_pEvtMgr 槽 0x0784A210（单次 deref）
 *   行移动 B9：主菜单用 WHEEL_CW/CCW，不用 UP/DOWN
 *
 * SMOD v2 红线（pack_smod.py/mod_v2.ld）：
 *   状态只放 __smod_bss（--bss 区）；无 .data/.bss/.got；符号全 Thumb。
 */
#include <stdint.h>
#include "menu_types.h"
#include "fn_grid.h"
#include "my_menu.h"
#include "confirm_touch.h"
#include "look_entry.h"
#include "interval_shot.h"

/* ---- 状态区（SMOD v2：可写状态放 .text 段，menu_a7c2 .text.zdata 同款范式；
 *      loader 将 code 映射 RWX；备选方案为 __smod_bss --bss 区，见 docs） ---- */
struct ov_state {
    menu_state_t st;
    unsigned last_key_ms;      /* B10 自触发冷却 */
    unsigned touch_origin_x, touch_origin_y;
    int installed;
    unsigned pad[11];
    /* ---- 批2 集成：R3 Fn 宫格 / R4 我的菜单（同区共享，按 ui_mode 路由） ---- */
    int ui_mode;               /* 0=菜单叠层 1=Fn 宫格 2=我的菜单 3=LOOK 浮层(R5) 4=确认框(R6)
                                * 5=间隔拍摄(R7)（默认 0，R1/R2 行为不变；未接线模式 fail-closed 回落菜单） */
    fn_grid_state_t fn;
    my_menu_state_t mm;
    /* ---- 批3 集成：R6 确认框（ui_mode=4）/ R5 LOOK 浮层（ui_mode=3）/ R7 间隔拍摄（ui_mode=5） ---- */
    confirm_touch_state_t ct;
    look_entry_state_t lk;
    interval_shot_state_t ivs;
};
__attribute__((section(".text.ovdata"), used, aligned(4)))
static struct ov_state g_state;
#define STATE (&g_state)

/* ---- 2.03 参考布局绝对地址（实机接线经 RLC1 重定位；构建期为参考值） ---- */
#define ADDR_OP_NEW      0x064C5C44u  /* PLT 桩，ARM 态，勿 +1（B30/B33） */
#define ADDR_EV_CTOR     0x06C5D2E9u
#define ADDR_EVMGR_PUSH  0x06C5E895u
#define ADDR_EVTMGR_SLOT 0x0784A210u  /* g_pEvtMgr，单次 deref（bug B6 族） */
#define ADDR_GET_MOUSE   0x69D430Du   /* getMousePosInFramebuffer */
#define MOUSE_INVALID    32767

#define KEY_ENTER_PRESS  0x15010042u
#define KEY_WHEEL_CW     0x15010092u
#define KEY_WHEEL_CCW    0x150100a2u
#define KEY_MENU_PRESS   0x150100f2u

/* overlay_render.c 渲染核（menu_overlay_mod_render.c 同款声明） */
void ov_render(unsigned char *rgb, const menu_state_t *s);

static unsigned ms_now(void)
{
    /* gettimeofday = ARM EABI syscall 169（mlv2_sys.h 同口径自写 svc） */
    struct { long s, us; } tv;
    register long r0 asm("r0") = (long)&tv;
    register long r1 asm("r1") = 0;
    register long r7 asm("r7") = 169;
    asm volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r7) : "memory");
    return (unsigned)(tv.s * 1000u + tv.us / 1000u);
}

/* B40 差值单键合成：只推单键，高亮与套用全由原厂完成（零新地址/零对象改写）。
 * 纪律：B10 冷却 300ms；B32 泄漏防护由 ctor/push 成对调用保证。 */
static void dispatch_key(uint32_t key)
{
    unsigned now = ms_now();
    void *(*op_new)(unsigned);
    void (*ctor)(void *, uint32_t, uint32_t, uint32_t);
    void (*push)(void *, void *, int);
    void *ev, *mgr;

    if (now - STATE->last_key_ms < 300) return;     /* B10 自触发冷却 */
    STATE->last_key_ms = now;

    op_new = (void *(*)(unsigned))(uintptr_t)ADDR_OP_NEW;
    ctor = (void (*)(void *, uint32_t, uint32_t, uint32_t))(uintptr_t)ADDR_EV_CTOR;
    push = (void (*)(void *, void *, int))(uintptr_t)ADDR_EVMGR_PUSH;
    ev = op_new(16);
    if (!ev) return;
    ctor(ev, key, 4, 1);                             /* B56：Event(key,4,1) */
    mgr = *(void **)(uintptr_t)ADDR_EVTMGR_SLOT;
    if (!mgr) return;
    push(mgr, ev, 1);                                /* flag=1（B31：flag=0 只入队） */
}

/* 差值推键（B40）：把 delta 行拆成 |delta| 次 WHEEL/UP/DOWN 单键 */
static void dispatch_delta(int delta, uint32_t key_cw, uint32_t key_ccw)
{
    int n = delta < 0 ? -delta : delta;
    uint32_t key = delta < 0 ? key_ccw : key_cw;
    int i;
    for (i = 0; i < n && i < 32; ++i) dispatch_key(key);
}

/* 触摸命中分发（与 QEMU harness 的 menu_hit_test 同源几何）：
 * 几何命中只用坐标（B22：禁调控件 isHit 等方法）；
 * 起点过滤 0x7FFF（B27）；单击一次 = 移动+ENTER（B46/B64）。 */
static int touch_tap(int x, int y)
{
    hit_result_t h;
    menu_action_t act;
    unsigned enter_before = STATE->st.ev_enter_dispatched;
    if (x == MOUSE_INVALID || y == MOUSE_INVALID) return 0;   /* B27 */
    h = menu_hit_test(&STATE->st, x, y);
    if (h.zone == ZONE_NONE || h.index < 0) return 0;
    act.type = ACT_TAP; act.a = x; act.b = y; act.c = act.d = 0;
    menu_apply(&STATE->st, &act);
    /* 值行/无子页箭头行 → 原厂路径：ENTER 单键（行移走 WHEEL，B9） */
    if (STATE->st.ev_enter_dispatched != enter_before) dispatch_key(KEY_ENTER_PRESS);
    return 1;
}

/* ---- 批2/批3 集成：ui_mode 路由（0=菜单 1=Fn 2=我的菜单 3=LOOK 4=确认框 5=间隔拍摄；
 * fail-closed：未知/未接线模式回落菜单渲染，R1/R2 语义零改动） ---- */

/* UI 模式切换（实机接线点：Fn 开合判定/我的菜单/LOOK 入口/确认框可见性/间隔拍摄入口调用；
 * QEMU/宿主由 harness 调）。 */
__attribute__((used))
void ov_mod_set_ui_mode(int m)
{
    if (m < 0 || m > 5) return;
    STATE->ui_mode = m;
}

/* 按 ui_mode 渲染当前叠层到 RGB888 surface（部署层呈现入口；
 * ov_mod_present 的 R1 契约不变，本入口供 R3/R4/R5/R6/R7 复用同一 surface）。 */
__attribute__((used))
void ov_mod_present_current(void *surface)
{
    if (!surface) return;
    if (STATE->ui_mode == 1) fn_grid_render(&STATE->fn, (unsigned char *)surface);
    else if (STATE->ui_mode == 2) my_menu_render(&STATE->mm, (unsigned char *)surface);
    else if (STATE->ui_mode == 3) look_entry_render(&STATE->lk, (unsigned char *)surface);
    else if (STATE->ui_mode == 4) confirm_touch_render(&STATE->ct, (unsigned char *)surface);
    else if (STATE->ui_mode == 5) interval_shot_render(&STATE->ivs, (unsigned char *)surface);
    else ov_render((unsigned char *)surface, &STATE->st);
}

/* 触摸路由：Fn/我的菜单/确认框走各自命中模型（B27/B22 纪律同款：只用坐标、哨兵拒投）。 */
static int touch_tap_routed(int x, int y)
{
    if (x == MOUSE_INVALID || y == MOUSE_INVALID) return 0;   /* B27 */
    if (STATE->ui_mode == 1) {
        STATE->fn.now_ms = ms_now();
        return fn_grid_tap(&STATE->fn, x, y) >= 0;
    }
    if (STATE->ui_mode == 2) {
        my_menu_tap(&STATE->mm, x, y);
        return 1;
    }
    if (STATE->ui_mode == 3) {
        /* R5 LOOK 浮层：入口命中→开浮层；点档→apply 桩切 LOOK（一次一发+冷却 fail-closed）。
         * 实机接线=write(0x7E5D) FD_APPLY（look_entry.c 注释），QEMU/宿主纯记账。 */
        return look_entry_tap(&STATE->lk, x, y, (unsigned long long)ms_now()) >= 0;
    }
    if (STATE->ui_mode == 5) {
        /* R7 间隔拍摄：行/弹层选项命中走 B64 单击=移动+ENTER+关闭；B44 弹层独占。 */
        return interval_shot_tap(&STATE->ivs, x, y, (unsigned long long)ms_now()) >= 0;
    }
    if (STATE->ui_mode == 4) {
        /* R6 确认框：点确定/取消按钮位=推 ENTER/MENU（确认语义零改写）；
         * 实机派发钩子=0x7FFF 哨兵改写后仍调原厂分发（B53），此处纯记账。 */
        int r = confirm_touch_tap(&STATE->ct, x, y, (unsigned long long)ms_now());
        return r == CT_ACT_ENTER || r == CT_ACT_MENU;
    }
    return touch_tap(x, y);
}

/* postMouseRelease 洞穴入口（0x69D551C bl 目标 0x754F860 口径）；
 * 实机接线走 pack_smod --hook（orig 字节须与固件原文一致，B28：入口 b.w、重放跳 +4）。
 * 注意：hook 体不调 orig——orig 由 trampoline 重放（menu_a7c2_trampoline.S 同款）；
 * 事件一律回落原厂分发（B53 fail-closed：吞事件会卡死输入）。 */
uint32_t ov_mod_touch_hook(void *queue, void *ev)
{
    int x, y;
    typedef int (*getpos_fn)(int, int *, int *);
    getpos_fn getpos = (getpos_fn)(uintptr_t)(ADDR_GET_MOUSE | 1u);
    (void)queue; (void)ev;
    if (getpos && !getpos(0, &x, &y)) {
        if (STATE->installed) touch_tap_routed(x, y);
    }
    return 0;
}

/* ---- 生命周期（pack_smod --on/--off 同一入口） ---- */
__attribute__((used))
int ov_mod_life(int on)
{
    if (on) {
        /* bss 已零初始化；装配状态（批2/批3：R3/R4/R6 模块一并初始化，ui_mode 默认菜单） */
        STATE->st.visible = 1;
        fn_grid_init(&STATE->fn);
        my_menu_init(&STATE->mm);
        mm_node_bind(mm_node_api_mock(), 0);
        confirm_touch_init(&STATE->ct);
        look_entry_init(&STATE->lk);
        interval_shot_init(&STATE->ivs);
        STATE->ui_mode = 0;
        STATE->installed = 1;
    } else {
        STATE->installed = 0;
    }
    return 0;
}
