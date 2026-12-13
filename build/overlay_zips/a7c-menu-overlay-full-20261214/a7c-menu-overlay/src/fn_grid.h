/* fn_grid.h — A7C II 式 Fn 12 宫格叠层模块（R3）
 * 工程: a7c-menu-overlay (A7C 一代 2.03, mlv2 .mod 叠层)
 * 设计参照: a7c2-menu-reference/pages/129（Fn 宫格全貌/创意外观）、
 *           pages/130（JPEG影像尺寸 子页态）——仅借设计与自绘，
 *           A7C II 二进制/地址/图形资源一律不平移（文字名按图转录=设计转录）。
 * 几何/配色按 PIL 像素量测定标（量测依据见各常量注释；汇总见 work/agent-A-r3-notes.md）。
 *
 * 构建约束（freestanding 兼容）：本模块仅用 <stdint.h>，不使用 stdio/FILE/malloc/
 * clock_gettime/任何系统调用；时间由调用方以 now_ms 入参喂入；日志只写内存字符串
 * （last_event）。文件 IO/时钟逻辑只允许出现在 tools/preview_r3.c（宿主侧）。
 * 渲染目标：RGB888 640x480x3 缓冲，自绘原语（不依赖 overlay_render.c 的 static 函数）。
 */
#ifndef FN_GRID_H
#define FN_GRID_H

#include <stdint.h>

/* ---- 画布 ---- */
#define FN_FB_W 640
#define FN_FB_H 480

/* ---- 宫格几何（129/130 实测，见 work/agent-A-r3-notes.md 量测表）----
 * 竖分隔线 1px #767676 于 x=106,213,320,427,534（列距 107）；
 * 横线 y=306..307 与 y=368..369 为 2px #767676，底线 y=426 为 1px #444444；
 * 行0 内区 y=308..365（58px），行1 内区 y=370..425（56px）。 */
#define FN_COLS                6
#define FN_ROWS                2
#define FN_SLOTS               12
#define FN_CELL_X(c)           ((c) * 107)      /* 列左边界；列宽 106（末列 535..639=105） */
#define FN_CELL_W              106
#define FN_GRID_TOP            306              /* 网格顶横线 */
#define FN_ROW0_Y              308
#define FN_ROW0_H              58
#define FN_MID_Y               368              /* 中横线（2px y368..369） */
#define FN_ROW1_Y              370
#define FN_ROW1_H              56
#define FN_GRID_BOT            427              /* 网格底（底线 y=426 之后） */
#define FN_LINE_X0             106              /* 首条竖线 */
#define FN_LINE_PITCH          107

/* 标题联动带：实测文字纵带 y=241..279（130 标题 242..279）；
 * 129 形态=图标 x240..269 + 文字 x275..401，组居中（中心 x≈320）；
 * 130 形态=纯文字 x224..414（该格无图标）。标题色 #DD6600。 */
#define FN_TITLE_Y0            241
#define FN_TITLE_Y1            280
#define FN_TITLE_CY            260

/* 底部「变更/返回」操作条：实测内容 y=438..470；
 * 变更组内容 x=278..410（图标+「变更」），返回组内容 x=474..624（MENU+↩）；
 * 命中键区取两组之间空隙中点 x=442 分界。 */
#define FN_BAR_Y0              434
#define FN_BAR_Y1              480
#define FN_BAR_CY              454
#define FN_CHANGE_X0           230
#define FN_CHANGE_X1           442
#define FN_BACK_X0             442
#define FN_BACK_X1             640

/* ---- 配色（批1口径 + 129/130 实测修正）----
 * 实测修正：Fn 宫格格底为纯黑 #000000（批1列表底 #222222 不适用于本页）；
 * 格内当前值文字为白 #DDDDDD（批1「橙值」口径不适用于本页）；
 * 橙 #DD6600 仅用于标题联动文字；选中格 #AA3300 填充 + #DD5500 1px 描边（实测）。 */
#define FN_C_BLACK    0x000000u
#define FN_C_LINE     0x767676u   /* 实测 (118,118,118) */
#define FN_C_LINE_DIM 0x444444u   /* 实测底线 (68,68,68) */
#define FN_C_WHITE    0xDDDDDDu
#define FN_C_ORANGE   0xDD6600u
#define FN_C_SELFILL  0xAA3300u
#define FN_C_SELOUT   0xDD5500u   /* 实测选中格描边 (221,85,0) */
#define FN_C_CHIPBG   0xDDDDDDu   /* AF-S 药丸底（实测） */
#define FN_C_CHIPFG   0x222222u   /* AF-S 药丸字（实测 (34,34,34)） */

/* ---- 键码（一处集中定义；OSAL 物理键码，非 Event ID）----
 * 出处：Tenderness-YU/a7c-look src/look203.c fn_tap() 与 docs/Fn触控_进展_2026-12-10.md
 * （经 a7c-adaptkit 挖掘记录 _mined/a7c-look.json 核对）：
 *   RIGHT 0x1AF「已验证（Fn 里右移一格）」/ ENTER 0x1AC「已验证（进入）」/
 *   LEFT  0x015「待验证」/ DOWN 0x030、UP 0x003（look203.c 注记）；
 *   MENU  0x1AB（a7c2-menu-reference/report.md KEY_DEFINITIONS 与 wb-mother verify 6/6 表）。
 * 不确定性：LEFT=0x015 未经实机验证；UP/DOWN 出自笔记注记而非逐键实测——见 notes。
 * 实机派发走 OSAL 输入队列 qid 0x7A0020（msg {key,0,1按下/0抬起,0}），
 * 另一合法路线为 B40 差值单键合成（docs/钩点-2.03.md）。 */
#define FN_KEY_TACT_UP     0x0003u
#define FN_KEY_TACT_DOWN   0x0030u
#define FN_KEY_TACT_RIGHT  0x01AFu
#define FN_KEY_TACT_LEFT   0x0015u
#define FN_KEY_TACT_ENTER  0x01ACu
#define FN_KEY_TACT_MENU   0x01ABu

/* 派发纪律（B10 300ms 自触发冷却；KNOWN_BUGS B10/B27/B40） */
#define FN_KEY_COOLDOWN_MS 300u    /* B10：<300ms 自触发，拒发 */
#define FN_KEY_PACE_MS     350u    /* 逐键节奏（>冷却），模拟实机按键间隔 */
#define FN_B27_SENTINEL    32767   /* 坐标哨兵：越界/哨兵点一律拒投 */

/* ---- 错误码 ---- */
#define FN_OK            0
#define FN_ERR_ARG      (-1)  /* 参数非法 */
#define FN_ERR_KEY      (-2)  /* 未知键码（fail-closed） */
#define FN_ERR_CLOSED   (-3)  /* Fn 未开（getFnMenuExistenceStatus 桩判定） */
#define FN_ERR_COOLDOWN (-4)  /* B10 冷却拒绝 */
#define FN_ERR_EMPTY    (-5)  /* 空槽/无效命中 */

/* ---- 命中结果：fn_grid_hit_test 返回值 ---- */
#define FN_HIT_NONE     (-1)
#define FN_HIT_CHANGE   12    /* 底部「变更」键区 */
#define FN_HIT_BACK     13    /* 底部「返回」键区（MENU+↩） */

/* ---- 格内容（设计转录：图标+当前值；名称按 129/130 标题转录）---- */
enum {
    FN_ICON_NONE = 0,  /* 纯文本值格（如 AWB / 14 M） */
    FN_ICON_LOOK,      /* 创意外观：ST 方框+闪光 */
    FN_ICON_METER,     /* 测光模式(推定)：矩形+圆环 */
    FN_ICON_STEADY,    /* 防抖(推定)：手掌+相机 */
    FN_ICON_PERSON,    /* 美肤效果(推定)：人像 */
    FN_ICON_CHIP,      /* 对焦模式：AF-S 白底药丸 */
    FN_ICON_ISO,       /* ISO感度(推定)：虚线框 */
    FN_ICON_TOUCH,     /* 触摸操作(推定)：角框+手指 */
    FN_ICON_CAMNOTE,   /* 快门音(推定)：相机+斜杠音符 */
    FN_ICON_FACEAF     /* 脸部AF(推定)：脸框+人像+AF/ON */
};
enum {
    FN_CELL_SELECT = 0,  /* 点=选中迁移+标题联动（129 例：创意外观） */
    FN_CELL_SUBPAGE = 1, /* 点=进入子页态（130 例：JPEG影像尺寸） */
    FN_CELL_EMPTY = 2    /* 空槽：按空白处理（B58/B65），点=无操作记账 */
};

typedef struct {
    const char *name;   /* 标题联动名（设计转录/推定见 notes） */
    const char *value;  /* 格内当前值（""=仅图标） */
    uint8_t icon;       /* FN_ICON_* */
    uint8_t kind;       /* FN_CELL_* */
} fn_cell_t;

/* ---- 状态 ---- */
typedef struct {
    fn_cell_t cells[FN_SLOTS];
    int cursor;             /* 选中槽 0..11 */
    int title_idx;          /* 标题联动槽（点格即联动） */
    int subpage;            /* 0=关 1=子页开（130 形态） */
    int subpage_slot;       /* 子页对应槽 */
    int real_slot;          /* 真实机器槽位模型（[Fn视图+0x17C] 桩读取结果；-1=未知） */
    int fn_open;            /* Fn 开合（getFnMenuExistenceStatus 桩） */
    unsigned ev_fn_tap;       /* 格点按计数 */
    unsigned ev_key_dispatched; /* 实际派发键数（逐键） */
    unsigned ev_fn_open;
    unsigned ev_fn_close;
    unsigned ev_subpage;      /* 子页开/关 */
    unsigned ev_action;       /* 变更/返回 操作条记账 */
    uint64_t now_ms;          /* 逻辑时钟（调用方喂真实时间；freestanding 无时钟） */
    uint16_t slot_present;    /* 槽位占用位图（bit0..11；fn_grid_load_slots 填，0xFFF=桩默认） */
    char last_event[64];      /* 最近事件（内存字符串，无 stdio） */
} fn_grid_state_t;

/* ---- API ---- */

/* 初始化：装载 129 设计转录的 12 格数据，cursor=0，Fn 开。 */
void fn_grid_init(fn_grid_state_t *s);

/* 打开/关闭 Fn（记账 ev_fn_open/ev_fn_close；联动 getFnMenuExistenceStatus 桩）。 */
void fn_grid_set_open(fn_grid_state_t *s, int open);

/* 自绘渲染到 RGB888 640*480*3（行优先）：黑底+标题联动+2x6 宫格+底部操作条。 */
void fn_grid_render(const fn_grid_state_t *s, unsigned char *rgb);

/* 命中测试：返回槽 0..11 / FN_HIT_CHANGE / FN_HIT_BACK / FN_HIT_NONE。
 * 哨兵/越界坐标（含 32767，B27）一律 FN_HIT_NONE。 */
int fn_grid_hit_test(const fn_grid_state_t *s, int x, int y);

/* 点按：格=选中迁移+标题联动+逐键派发（BFS 真实槽位命中，失败 fail-closed 状态不动）；
 * 变更=派发语义记账； 返回=关子页/关 Fn。写 last_event。返回命中 id 或错误码。 */
int fn_grid_tap(fn_grid_state_t *s, int x, int y);

/* BFS 真实槽位命中：from→to 最短路径，写方向键序列到 keys_out，返回键数。
 * 图=12 槽位 4 方向跳转（FN_BFS_REAL_TRANSITIONS=1 用 A7C 实机 ViewFnMenu 键转义
 * 语义：RIGHT +1 环/LEFT -1 环/DOWN(<=5:+6,6..10:-5,11:0)/UP(>5:-6,1..5:+5,0:11)，
 * 出处 menu_touch_full.c:463-485 与 look203.c:2706-2714；=0 用纯几何 4 邻接备用模型）。
 * 路径只含方向键；ENTER 由 fn_grid_tap 在路径后追加（look203 fn_tap 语义）。 */
int fn_grid_bfs_path(int from_slot, int to_slot, uint32_t *keys_out, int max_keys);

/* 真实槽位表读取桩（参数化，禁抄 A7C II/ZVE10 偏移）：
 * fn_view=Fn 视图基址指针；cur_off=当前槽位字偏移；slot_tab_off=槽位占用表字节偏移；
 * empty_sentinel=空槽哨兵。读到的当前槽写入 s->real_slot，占用位写 s->slot_present。
 * A7C 自有扫描结论（挖据记录值，上机前须按 docs/钩点-2.03.md 口径现算复核）：
 *   当前槽位=[fn_view+0x17C]（0..11）；空槽=[fn_view+0x2CC+slot*8]==0xFFFFFF1F。 */
int fn_grid_load_slots(fn_grid_state_t *s, const volatile unsigned *fn_view,
                       unsigned cur_off, unsigned slot_tab_off, unsigned empty_sentinel);

/* 逐键派发桩（严禁批量连发；一次一发）：
 * 1) 未知键码拒发（fail-closed）；2) Fn 开合判定（getFnMenuExistenceStatus 桩）未开拒发；
 * 3) B10 冷却：距上次成功派发 <300ms 拒发；4) 成功记账。
 * 实机侧应走 OSAL 队列 qid 0x7A0020 按下+抬起各一条；本桩只做判定与记账。 */
int fn_dispatch_key(uint32_t key, uint64_t now_ms);

/* getFnMenuExistenceStatus 接线点（实机传入真函数；NULL=用 fn_grid_set_open 的桩值）。 */
void fn_grid_set_fn_existence(int (*fn_exists)(void));

/* 派发计数只读回执（与 fn_grid_state_t.ev_key_dispatched 同源口径核对用）。 */
unsigned fn_dispatch_count(void);

#endif /* FN_GRID_H */
