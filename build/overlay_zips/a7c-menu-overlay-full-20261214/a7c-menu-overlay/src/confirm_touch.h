/* confirm_touch.h — R6 原生确认框触控（自绘确认框 + 命中判定 + 派发记账）
 * 工程: a7c-menu-overlay（A7C 一代 2.03, mlv2 .mod 叠层）—— 批3 R6
 * 设计参照: a7c2-menu-reference/pages/392-曝光-颜色-曝光-选项09.png（弹窗样式 + 确定/取消
 *           按钮几何，PIL 量测=work/agent-B-r6-measure.py）、pages/01-主-格式化.png
 *           （格式化确认流，只读观察对象，见 docs/观察-格式化确认框.md）——仅借设计与自绘，
 *           A7C II 二进制/地址/图形资源一律不平移。
 *
 * ★ 确认语义红线（绝不改写）：
 *   本模块只做「触摸 → 键」映射记账：点「确定」按钮位 = 推 ENTER；点「取消」按钮位 = 推 MENU。
 *   不代答、不跳过原厂确认流程、不自造结果、不自关弹窗——确认与否由原厂确认流程自己走完。
 *
 * ★ 派发纪律（CHANHF KNOWN_BUGS B53/B55/B57/B63/B64 + B10/B27/B44）：
 *   ① B53 吞事件（不调原函数直接返回）会卡死输入——实机命中按钮时【仍调原厂分发函数】：
 *      0x7FFF 哨兵坐标改写法（事件坐标改写后原样放行，原厂见哨兵坐标判无效命中=不落任何控件），
 *      绝不吞事件；QEMU/宿主只做记账模拟（本模块默认行为）。
 *   ② B55/B63：ENTER 一次一发。pop_enter 自己已发 ENTER，提交分支若再自带一次就是双发
 *      （弹层关掉后第二次落到父级行）——实机派发走 OSAL 0x1AC 或 B40 Event 0x15010042
 *      两条路线【二选一，勿双发】；本模块 consumed 闸即为防双发记账。
 *   ③ B57：0x17f5e9f0 / 0x17ef70c8 两类控件原厂不处理触摸——按钮命中走【键合成】（ENTER/MENU），
 *      不走坐标事件。
 *   ④ B64：单击一次 = 决定 + ENTER/MENU（一次一发）；不做两段式。
 *   ⑤ B10：派发冷却 300ms（自触发防护）；B27：坐标哨兵 32767 / 越界一律 miss；
 *      B44：确认框分支独占——框内任何失败一律返回，不回落父级菜单行逻辑。
 *
 * ★ 构建约束（freestanding 三线共用；mod 线 -DOV_MOD_BUILD -ffreestanding -nostdlib）：
 *   本模块 .c/.h 内【禁止】stdio/FILE/printf/malloc/clock_gettime/系统调用/文件 IO；
 *   时间戳一律 now_ms 入参（调用方喂真实时间，模块只做差值判冷却）；日志只写内存字符串
 *   （last_event[64]）。渲染目标：RGB888 640x480x3 缓冲，自绘原语（不依赖 overlay_render.c）。
 *   字形：src/glyph_data.h（只读内联）+ 自带回退表（消/执/所/有/将，390 字集缺字；
 *   生成口径=tools/gen_font.py，work/agent-B-r6-measure.py --gen-fallback 产出存档）。
 *
 * ★ 格式化框（kind=CT_KIND_FORMAT）：只读观察态【默认不动、不接管】——
 *   hit_test 仅做几何观察回报，tap 拒派发（CT_ERR_READONLY），ENTER/MENU 派发计数恒不增。
 *   结论建议见 docs/观察-格式化确认框.md（本轮=建议不动格式化框）。
 */
#ifndef CONFIRM_TOUCH_H
#define CONFIRM_TOUCH_H

#include <stdint.h>

/* ---- 画布 ---- */
#define CT_FB_W 640
#define CT_FB_H 480

/* ---- 自绘确认框几何（392 PIL 实测定标；量测出处 work/agent-B-r6-measure.py 输出） ----
 * 392 弹窗样式：标题带 y0..52 + 标题分隔线 y=53（#666666 全宽）+ 内容带 y54..425
 * + 底栏分隔线 y=426（#777777 全宽）+ 底栏操作带 y427..480（内容墨迹 y438..469）。
 * 确定/取消按钮位与 392 底栏两组几何对齐：
 *   「MENU 取消」组 bbox x405..492 y438..469（中心 448.5, 453.5）
 *   「● OK」组 bbox x568..618 y441..466（中心 593, 453.5）
 * 自绘按钮框取 90x38 覆盖两组并含 2~4px 容差，中心对齐组中心。 */
#define CT_TITLE_Y0        0
#define CT_TITLE_SEP_Y     53     /* 标题分隔线（392 实测 y=53 #666666 全宽） */
#define CT_BODY_CY         240    /* 正文居中带（392 值框带 y244..299 同高带，取带中心） */
#define CT_BODY_LINE       58     /* 正文行距 */
#define CT_BAR_SEP_Y       426    /* 底栏分隔线（392 实测 y=426 #777777 全宽） */
#define CT_BAR_TOP         427

#define CT_BTN_Y           434    /* 按钮框顶（y434..471，覆盖 392 组墨迹 y438..469） */
#define CT_BTN_H           38
#define CT_CANCEL_X        404    /* 取消框 x404..493（中心 x=448.5，对齐 392「MENU取消」组中心） */
#define CT_CANCEL_W        90
#define CT_OK_X            548    /* 确定框 x548..637（中心 x=592.5，对齐 392「●OK」组中心 593） */
#define CT_OK_W            90

/* ---- 配色（392/01 PIL 实测采样） ---- */
#define CT_C_BLACK   0x000000u   /* 背景（392 采样 (0,0)=000000） */
#define CT_C_TEXT    0xDDDDDDu   /* 正文/按钮字（392 采样 221,221,221） */
#define CT_C_SEP1    0x666666u   /* 标题分隔线（392 y=53 实测 (102,102,102)） */
#define CT_C_SEP2    0x777777u   /* 底栏分隔线（392 y=426 实测 (119,119,119)） */
#define CT_C_FRAME   0x555555u   /* 按钮描边（392 值框描边/01 底栏按钮描边实测 #555555） */
#define CT_C_SELFILL 0xAA3300u   /* 焦点按钮填充（392 选中值框/01 橙格 #AA3300） */
#define CT_C_SELOUT  0xDD5500u   /* 焦点按钮描边（01 橙格描边 #DD5500） */
#define CT_C_DIM     0x777777u   /* 次要文字（只读观察标记） */

/* ---- 弹层能力边界（gap-analysis §三 / KNOWN_BUGS 三类弹层） ----
 * 本模块接管范围 = 确认类弹窗的【确定/取消按钮触控】（I5 残余缺口）。
 * 选项点选类（partial-dialog 263：大行点选+空白返回，S6/chanhf B40 键合成已覆盖）
 *   与数值微调类（micro-change 34 / option-row 14）【不在本模块】——归属：
 *   chanhf v156 弹层独占分支（B40 delta 键合成 + pop_enter）/ MenuTouchFull 点行应用。 */

/* ---- kind ---- */
#define CT_KIND_GENERIC  0   /* 通用确认（弹窗+正文+确定/取消） */
#define CT_KIND_FORMAT   1   /* 格式化确认：只读观察态（默认不动、不接管） */

/* ---- 焦点 / 命中 ---- */
#define CT_FOCUS_NONE    0
#define CT_FOCUS_OK      1   /* 焦点=确定（默认，392「●OK」为主操作位） */
#define CT_FOCUS_CANCEL  2   /* 焦点=取消 */

#define CT_BTN_NONE      0
#define CT_BTN_OK        1   /* 确定按钮位 */
#define CT_BTN_CANCEL    2   /* 取消按钮位 */

/* ---- tap/key 返回：动作（正）与错误码（负，fn_grid.h 风格） ---- */
#define CT_ACT_MISS      0   /* 空白/哨兵/越界 → miss（B27 一律 miss） */
#define CT_ACT_ENTER     1   /* 点确定 → 推 ENTER */
#define CT_ACT_MENU      2   /* 点取消 → 推 MENU */

#define CT_OK            0
#define CT_ERR_ARG       (-1)  /* 参数非法 */
#define CT_ERR_KEY       (-2)  /* 未知键码（fail-closed） */
#define CT_ERR_CLOSED    (-3)  /* 确认框未打开（fail-closed 拒投） */
#define CT_ERR_COOLDOWN  (-4)  /* B10 300ms 冷却拒绝 */
#define CT_ERR_READONLY  (-5)  /* kind=格式化：只读观察态拒派发 */
#define CT_ERR_ONESHOT   (-6)  /* 一次一发：本次确认已派发过（B55/B63 防双发） */

/* ---- 派发纪律常量 ---- */
#define CT_KEY_COOLDOWN_MS  300u    /* B10：<300ms 自触发，拒发（fn_grid 同值） */
#define CT_B27_SENTINEL     32767   /* 坐标哨兵：x/y 等于 32767 一律 miss */

/* ---- 键码（一处集中定义；两套路线二选一勿双发，B55/B63） ----
 * 路线 A：OSAL 物理键码（qid 0x7A0020 按下+抬起各一条）：ENTER 0x1AC / MENU 0x1AB
 *         （fn_grid.h FN_KEY_TACT_* 同源；look-kit 派发范式）。
 * 路线 B：B40 键合成 Event：ENTER 0x15010042 / MENU 0x150100f2
 *         （Event(key,4,1) + EventManager::push(mgr,ev,1)，B56 仅此形态有效）。 */
#define CT_KEY_TACT_ENTER   0x01ACu
#define CT_KEY_TACT_MENU    0x01ABu
#define CT_EV_ENTER         0x15010042u
#define CT_EV_MENU          0x150100f2u

/* ---- 状态（OVL_STATE 对接建议字段名；lead 接 overlay_agent.c 时可原样平移） ----
 * 语义：ev_enter/ev_menu = 命中按钮且【成功派发】的事件数；
 *      enter_dispatched/menu_dispatched = 派发桩实际调用数（宿主模拟=同步递增；
 *      实机经派发钩子成功才递增，两列独立读数可对账）。拒发路径两者均不增。 */
typedef struct {
    int visible;                 /* 0=关 1=开（原厂确认框可见性，本模块不自造） */
    int kind;                    /* CT_KIND_GENERIC / CT_KIND_FORMAT（只读观察态） */
    int focus;                   /* 焦点按钮 CT_FOCUS_*（确定/取消） */
    int button_hit;              /* 最近一次有效命中 CT_BTN_*（miss/拒发时不动） */
    unsigned ev_open;            /* open 次数 */
    unsigned ev_enter;           /* 点确定 → ENTER 派发事件数 */
    unsigned ev_menu;            /* 点取消 → MENU 派发事件数 */
    unsigned ev_miss;            /* 空白/哨兵/越界 miss 数 */
    unsigned enter_dispatched;   /* ENTER 派发桩调用数 */
    unsigned menu_dispatched;    /* MENU 派发桩调用数 */
    /* 扩展字段（对接可选；命名保持小写下划线） */
    unsigned ev_close;           /* close 次数 */
    unsigned ev_deny;            /* 只读观察态拒派发数（kind=1） */
    unsigned ev_cooldown;        /* B10 冷却拒发数 */
    unsigned ev_oneshot;         /* 一次一发防双发拒发数（B55/B63） */
    unsigned long long last_dispatch_ms; /* B10 冷却基准（上次成功派发时刻） */
    int consumed;                /* 本次确认已派发过（1=拒再派发，open 时清零） */
    char last_event[64];         /* 最近事件（内存字符串，无 stdio） */
} confirm_touch_state_t;

/* ---- API（契约名：可扩展不得改名） ---- */

/* 初始化：关框、kind=0、焦点=确定、计数清零。 */
void confirm_touch_init(confirm_touch_state_t *s);

/* 打开确认框：kind=CT_KIND_GENERIC(0) 通用确认 / CT_KIND_FORMAT(1) 格式化（只读观察态）。
 * 记账 ev_open；重置 consumed（新一次确认重新允许一次派发）。 */
void confirm_touch_open(confirm_touch_state_t *s, int kind);

/* 关闭确认框（原厂确认流程走完后由调用方收起；记账 ev_close）。 */
void confirm_touch_close(confirm_touch_state_t *s);

/* 自绘渲染到 RGB888 640*480*3（行优先）：392 弹窗样式（标题带+正文+确定/取消按钮）。
 * visible=0 时不绘任何内容（交还原厂画面）。kind=1 附加只读观察标记（ASCII）。 */
void confirm_touch_render(const confirm_touch_state_t *s, unsigned char *rgb888);

/* 命中测试（纯几何、无副作用）：返回 CT_BTN_OK / CT_BTN_CANCEL / CT_BTN_NONE。
 * 哨兵 32767、越界、框未开 → CT_BTN_NONE（B27/B44 fail-closed）。
 * kind=1 只读观察态仍按几何回报（观察口径），但 tap 拒派发。 */
int confirm_touch_hit_test(const confirm_touch_state_t *s, int x, int y);

/* 点按：命中按钮位 → 推 ENTER（确定）/MENU（取消），返回 CT_ACT_ENTER/CT_ACT_MENU；
 * 空白/哨兵/越界 → CT_ACT_MISS（B27）；拒发路径返回负错误码。
 * 纪律：一次一发（consumed 闸，B55/B63）+ B10 300ms 冷却 + fail-closed
 * （框未开/只读态/未知态一律拒投，不回落任何父级逻辑，B44）。
 * 确认语义零改写：只记账+（钩子）推键，不代答、不关框、不自造结果。 */
int confirm_touch_tap(confirm_touch_state_t *s, int x, int y, unsigned long long now_ms);

/* 扩展：物理按键与触控【共用同一状态机】（一次一发+冷却+fail-closed 同 tap）。
 * key=CT_KEY_TACT_ENTER → 确定路径；CT_KEY_TACT_MENU → 取消路径；未知键 CT_ERR_KEY。 */
int confirm_touch_key(confirm_touch_state_t *s, int key, unsigned long long now_ms);

/* ---- 派发钩子（实机接线点；宿主/QEMU 默认纯记账模拟） ----
 * action = CT_ACT_ENTER / CT_ACT_MENU。
 * 实机实现要求（写在 confirm_touch.c 派发桩注释）：
 *   B53：命中按钮位时把【原厂触摸事件坐标改写为 0x7FFF 哨兵】后仍调原厂分发函数
 *        （不吞事件、不短路原函数）；随后键合成推送对应键。
 *   B55/B63：ENTER 路线 OSAL 0x1AC 与 B40 Event 0x15010042 二选一，勿双发；
 *        若上游 pop_enter 分支已含 ENTER，本钩子不得再补发。 */
typedef void (*ct_dispatch_fn)(void *ctx, int action);
void confirm_touch_set_dispatch_hook(ct_dispatch_fn fn, void *ctx);

/* 派发计数只读回执（与 state 内计数同源口径对账用）。 */
unsigned ct_dispatch_count(void);

#endif /* CONFIRM_TOUCH_H */
