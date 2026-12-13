/* look_entry.h — A7C 2.03 「创意外观 Creative Look」入口 + LOOK 档位浮层叠层模块（R5）
 * 工程: a7c-menu-overlay (A7C 一代 2.03, mlv2 .mod 叠层)
 * 设计参照: a7c2-menu-reference/pages/129（Fn 宫格 slot0=创意外观 入口形态）——仅借设计与自绘；
 *           LOOK 档位浮层形态参照 look-kit 实拍 work/a7c-203-look-kit/docs/overlay.jpg
 *           （标题「创意 LOOK」+ 当前档行「NN 档名」+ 右上「离开」+ 左侧竖排档位列表
 *            + 底部「强度 N%」橙色强度条；A7C 一代实拍形态转录，非 A7C II 图形资源）。
 *           A7C II 二进制/地址/图形资源一律不平移（红线）。
 * 几何/配色：pages/129 按 PIL 像素量测定标（work/agent-A-r5-measure.py §[1]）；
 *           浮层形态比例按 overlay.jpg 透视近似 + 上游真机硬约束（§[2]/§[4]）。
 *
 * 【机制链（2.03 实机已跑通方案，只文档化/桩化，本批不做实机）】
 *   look-kit（huannanfeng/a7c-203-look-kit）实机链路：
 *     触摸抬手 → WidgetSystem::postMouseRelease 钩子 0x69D551C（4B：fff742ff→79f35a da）
 *     → cave 0x754E9D4（688B 载荷）→ dlopen /tmp_bt/a7c-look-ui12.so（=ui_self24.so）
 *     → dlsym Sony 符号建图层/控件 → 点档位 → write(0x7E5D)（FD_APPLY）→ zvc_fl4_203.ko 换 LOOK。
 *   FD_APPLY 语义（挖掘记录互证）：svc/write r0=0x7E5D，r1=压缩调整字（值，非指针），
 *     r2=槽号（1 起始；0=关闭）。包内 slot_idx 0 起始——两套编号混用=档位整体错位一位。
 *   本模块的 look_entry_apply_slot() 即该链路的集成缝：QEMU/宿主只记账（fail-closed 桩），
 *   实机注释指向真实 write(0x7E5D) 链；zvc kmod 缺口（round14 insmod USB 掉线未定论）不阻塞。
 *   详见 docs/对表-创意外观档位.md 与 work/agent-A-r5-notes.md。
 *
 * 构建约束（freestanding 兼容，同 fn_grid.h 范式）：仅 <stdint.h>，无 stdio/FILE/malloc/
 * 时钟/系统调用；时间由调用方以 now_ms 喂入；日志只写内存字符串（last_event）。
 * 渲染目标：RGB888 640x480x3 缓冲直画（不依赖 overlay_render.c / fn_grid.c）。
 */
#ifndef LOOK_ENTRY_H
#define LOOK_ENTRY_H

#include <stdint.h>

/* ---- 画布 ---- */
#define LOOK_FB_W 640
#define LOOK_FB_H 480

/* ---- 档位表 ----
 * 数据源：work/a7c-203-look-kit/docs/18档对照.md（18 槽 v3.6：浮层显示/完整名/上游键名）。
 * 16 档对表=原始 16 槽包（0x1000 包头 + 16×2048B）与 18 槽 v3.6（0x1000 + 18×2048B=40,960B）
 * 的差异=多出第 17/18 槽（2383 柯达 2383 / 800T 电影 800T；只换包不换库时该两槽点到空数据）；
 * 缩写名规则与 .relro_padding 136B 命名空间约束见 docs/对表-创意外观档位.md。 */
#define LOOK_SLOTS_18       18
#define LOOK_SLOTS_16       16
#define LOOK_ENTRY_SLOTS_MAX 18

/* ---- LOOK 浮层几何（look-kit 实拍形态换算/上游真机硬约束；work/agent-A-r5-measure.py §[2][4]）----
 * 标题「创意 LOOK」居顶；当前档行「NN 档名」紧贴其下；右上「离开」100x54（README 原厂尺寸，
 * 四边 20px 触摸死区纪律）；左侧竖排档位列表每页 7 档 + 上一页/下一页（实拍形态）；
 * 底部「强度 N%」+ 橙色强度条（10%–100%，实测区间）。行距 44px=上游真机手指实测硬约束
 * （a7c-look-picker docs/03-ui-spec.md ROW_STEP），行高 36 设计取值。 */
#define LOOK_TITLE_CY       40
#define LOOK_CUR_CY         72
#define LOOK_LEAVE_X        520
#define LOOK_LEAVE_Y        20
#define LOOK_LEAVE_W        100
#define LOOK_LEAVE_H        54
#define LOOK_LIST_X         8
#define LOOK_LIST_W         224
#define LOOK_LIST_Y0        84
#define LOOK_ROW_PITCH      44
#define LOOK_ROW_H          36
#define LOOK_ROWS_PER_PAGE  7    /* 每页 7 档（实拍）；18 档=3 页（7/7/4） */
#define LOOK_ROW_PREV       7    /* 「上一页」行号（页内） */
#define LOOK_ROW_NEXT       8    /* 「下一页」行号（页内） */
#define LOOK_LIST_ROWS      9    /* 7 档 + 上一页 + 下一页 */
#define LOOK_STR_LABEL_X    240
#define LOOK_STR_CY         444
#define LOOK_STR_BAR_X0     360
#define LOOK_STR_BAR_X1     620
#define LOOK_STR_BAR_Y0     436
#define LOOK_STR_BAR_H      16
#define LOOK_STRENGTH_MIN   10   /* 强度 10%–100%，步进 10（look-kit README 实测区间） */
#define LOOK_STRENGTH_MAX   100
#define LOOK_STRENGTH_STEP  10

/* 场景A「叠层菜单入口」几何（批1 overlay_render.c 口径自绘；行=48px 大条目行）：
 * 入口行=「创意外观」，值=当前 LOOK 档短名；行命中→打开 LOOK 浮层。 */
#define LOOK_MENU_ROW_H     48
#define LOOK_MENU_ROW_X     136
#define LOOK_MENU_ROW_W     504
#define LOOK_MENU_ROW0_Y    32
#define LOOK_MENU_N_ROWS    5
#define LOOK_MENU_ENTRY_ROW 2    /* 「创意外观」所在行（0 起） */

/* 场景B「Fn 宫格入口」几何（pages/129 实测，work/agent-A-r5-measure.py §[1]，
 * 与 fn_grid.h 同源数字、本脚本独立复测一致）： */
#define LOOK_FN_COLS        6
#define LOOK_FN_CELL_X(c)   ((c) * 107)   /* 竖线 x=106,213,320,427,534，列距 107 */
#define LOOK_FN_CELL_W      106
#define LOOK_FN_GRID_TOP    306           /* 横线 y306-307 / 368-369 (2px #767676)；底线 y426 (1px #444444) */
#define LOOK_FN_ROW0_Y      308
#define LOOK_FN_ROW0_H      58
#define LOOK_FN_MID_Y       368
#define LOOK_FN_ROW1_Y      370
#define LOOK_FN_ROW1_H      56
#define LOOK_FN_GRID_BOT    427
#define LOOK_FN_LINE_X0     106
#define LOOK_FN_LINE_PITCH  107
#define LOOK_FN_TITLE_Y0    242           /* 标题墨迹 y242..278（129 实测 bbox） */
#define LOOK_FN_TITLE_CY    260
#define LOOK_FN_BAR_CY      454           /* 底栏内容 y438..469（129 实测 bbox） */

/* ---- 配色（批1/R3 口径 + 129/实拍修正；#AA3300/#DD5500/#DDDDDD/#DD6600 为项目通色）---- */
#define LOOK_C_BLACK    0x000000u
#define LOOK_C_LISTBG   0x222222u   /* 批1 列表底 */
#define LOOK_C_WHITE    0xDDDDDDu
#define LOOK_C_GREY     0x777777u
#define LOOK_C_ORANGE   0xDD6600u   /* 标题橙（129 实测 #DD6600） */
#define LOOK_C_SELFILL  0xAA3300u   /* 选中填充（129 实测） */
#define LOOK_C_SELOUT   0xDD5500u   /* 选中描边（129 实测） */
#define LOOK_C_LINE     0x767676u   /* 宫格线（129 实测） */
#define LOOK_C_LINE_DIM 0x444444u   /* 宫格底线（129 实测） */
#define LOOK_C_BARFILL  0xDD6600u   /* 强度条橙填充（实拍照片 #FF9000 系曝光漂移，取项目橙） */
#define LOOK_C_BARBG    0x444444u   /* 强度条槽底（设计取值） */

/* ---- 纪律常量 ---- */
#define LOOK_APPLY_COOLDOWN_MS 300u  /* B10 300ms 自触发冷却（fn_grid 同口径） */
#define LOOK_APPLY_PACE_MS     350u  /* 逻辑时钟步进（>冷却） */
#define LOOK_B27_SENTINEL      32767 /* B27 坐标哨兵：一律判 miss */

/* ---- 错误码（fn_grid.h 风格）---- */
#define LOOK_OK            0
#define LOOK_ERR_ARG      (-1)  /* 参数非法/未命中（含 B27 哨兵与越界坐标） */
#define LOOK_ERR_SLOT     (-2)  /* 槽位非法（<0 或 >=n_slots；fail-closed） */
#define LOOK_ERR_CLOSED   (-3)  /* 浮层未开（apply/tap 点档拒绝；fail-closed） */
#define LOOK_ERR_COOLDOWN (-4)  /* B10 冷却拒绝 */
#define LOOK_ERR_EMPTY    (-5)  /* 空行/无效命中（空页行按空白处理，B58/B65 同款） */

/* ---- 命中结果：look_entry_hit_test 返回值 ---- */
#define LOOK_HIT_NONE       (-1)
#define LOOK_HIT_ENTRY_MENU 200   /* 场景A 叠层菜单「创意外观」入口行 */
#define LOOK_HIT_ENTRY_FN   201   /* 场景B Fn 宫格 slot0 创意外观入口 */
#define LOOK_HIT_CLOSE      202   /* 「离开」（关闭浮层） */
#define LOOK_HIT_STRENGTH   203   /* 强度条 */
#define LOOK_HIT_PREV       204   /* 「上一页」 */
#define LOOK_HIT_NEXT       205   /* 「下一页」 */

/* ---- 场景（visible=0 时渲染入口场景；visible=1 渲染 LOOK 浮层）---- */
#define LOOK_SCENE_MENU 0   /* 叠层菜单内入口行高亮 */
#define LOOK_SCENE_FN   1   /* Fn 宫格入口（slot0=创意外观） */

/* ---- 状态（集成接线依据；QEMU OVL_STATE 建议字段：visible/cursor/n_slots/sel/
 * page/strength/ev_open/ev_select/ev_close/ev_dispatch/last_event）---- */
typedef struct {
    int visible;          /* 0=入口场景 1=LOOK 档位浮层开 */
    int scene;            /* LOOK_SCENE_*（visible=0 时生效） */
    int cursor;           /* 浮层列表焦点档 0..n_slots-1 */
    int n_slots;          /* 档数：18（v3.6 包）/16（原始包对装时） */
    int sel;              /* 已应用 LOOK 档 0..n_slots-1；-1=未选 */
    int page;             /* 列表页 0..(n_slots+6)/7-1 */
    int strength;         /* 强度 10..100 步进 10 */
    unsigned ev_open;     /* 浮层打开计数 */
    unsigned ev_select;   /* 点档选中计数 */
    unsigned ev_close;    /* 浮层关闭计数 */
    unsigned ev_dispatch; /* apply 桩成功派发计数（实机=write(0x7E5D) 次数） */
    unsigned ev_page;     /* 翻页计数 */
    unsigned ev_strength; /* 强度调节计数 */
    unsigned ev_miss;     /* miss/拒绝记账（含哨兵） */
    unsigned long long now_ms;        /* 逻辑时钟（调用方喂真实时间） */
    unsigned long long last_apply_ms; /* 上次成功 apply 时间（B10 冷却） */
    int have_apply;
    char last_event[64];  /* 最近事件（内存字符串，无 stdio） */
} look_entry_state_t;

/* ---- 档位表（18 槽 v3.6；来源=18档对照.md，禁止改动名序）---- */
typedef struct {
    const char *short_name; /* 浮层显示（仓库库内名；闪存版缩写） */
    const char *full_name;  /* 完整名 */
    const char *upstream;   /* 上游键名（来源标注） */
} look_slot_info_t;

/* 只读档位表（n=18）。 */
const look_slot_info_t *look_entry_slots(int *n);

/* ---- API（集成契约：可扩展但不得改名）---- */

/* 初始化：visible=0 scene=LOOK_SCENE_MENU，n_slots=18，sel=0（FL，同 look.conf slot=1 1 起始口径
 * → 槽0；强度=100），cursor=0 page=0。 */
void look_entry_init(look_entry_state_t *s);

/* 自绘渲染到 RGB888 640*480x3（行优先）：
 * visible=1 → LOOK 浮层（标题/当前档行/档位列表+当前档高亮/强度条/离开）；
 * visible=0 → 入口场景 A（叠层菜单「创意外观」行高亮）或 B（Fn 宫格 slot0=创意外观）。 */
void look_entry_render(const look_entry_state_t *s, unsigned char *rgb888);

/* 命中测试：槽位 0..17（浮层行）/ LOOK_HIT_ENTRY_MENU / LOOK_HIT_ENTRY_FN /
 * LOOK_HIT_CLOSE / LOOK_HIT_STRENGTH / LOOK_HIT_PREV / LOOK_HIT_NEXT / LOOK_HIT_NONE。
 * B27 哨兵 32767 与越界坐标一律 LOOK_HIT_NONE。 */
int look_entry_hit_test(const look_entry_state_t *s, int x, int y);

/* 点按联动（入口命中→打开浮层；浮层内点档→look_entry_apply_slot 切 LOOK 档）：
 * visible=0：入口行/slot0 命中 → 开浮层（ev_open++）；其余 miss 记账。
 * visible=1：档行→apply_slot（成功才 sel/cursor 迁移，fail-closed 状态不动）；
 * 离开→关浮层（ev_close++）；上一页/下一页→翻页（ev_page++）；强度条→按点击比例
 * 取整到 10% 步进（ev_strength++）。返回命中 id 或错误码。写 last_event。 */
int look_entry_tap(look_entry_state_t *s, int x, int y, unsigned long long now_ms);

/* 应用 LOOK 档桩（一次一发 + B10 冷却 + fail-closed）：
 * 1) slot 非法拒（LOOK_ERR_SLOT）；2) 浮层未开拒（LOOK_ERR_CLOSED）；
 * 3) 距上次成功 apply <300ms 拒（LOOK_ERR_COOLDOWN）；4) 成功记账（ev_dispatch++）。
 * QEMU/宿主只记账不写机；实机侧接线=FD_APPLY：write(0x7E5D, packed, slot+1)
 * （r1=压缩调整字 contrast+9|sat<<5|hl<<10|sh<<15|fade<<20|strength10<<24，值非指针；
 *   r2=槽号 1 起始，0=关闭；包内 slot_idx 0 起始勿混用；缺 zvc kmod 时返回 EBADF）。
 * 【严禁批量连发】本文件不存在任何批量派发接口。 */
int look_entry_apply_slot(look_entry_state_t *s, int slot, unsigned long long now_ms);

/* apply 桩累计计数只读回执（与 state.ev_dispatch 同源核对）。 */
unsigned look_entry_apply_count(void);

#endif /* LOOK_ENTRY_H */
