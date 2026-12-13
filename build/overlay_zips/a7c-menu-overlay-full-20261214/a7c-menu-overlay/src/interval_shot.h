/* interval_shot.h — A7C II 式「间隔拍摄」功能页 + 选项弹层（R7）
 * 工程: a7c-menu-overlay (A7C 一代 2.03, mlv2 .mod 叠层)
 * 设计参照: a7c2-menu-reference/pages/301（间隔拍摄功能 1/2）、306/307（2/2：
 *   间隔内的快门类型 / 拍摄间隔优先）、263（选项弹层 partial-dialog 形态）——
 *   仅借设计与自绘，A7C II 二进制/地址/图形资源一律不平移（文字名按图转录=设计转录）。
 * 几何/配色按 PIL 像素量测定标（work/agent-C-r7-measure.py 输出；汇总见
 *   work/agent-C-r7-notes.md §2 与 docs/走查表-R7.md §3）。
 *
 * 构建约束（freestanding 兼容，同 fn_grid.h 口径）：仅 <stdint.h>；无 stdio/FILE/
 * malloc/时钟/系统调用；时间由调用方以 now_ms 入参喂入（逻辑时钟）；日志只写内存
 * 字符串 last_event。文件 IO/时钟只允许出现在 tools/preview_r7.c（宿主侧）。
 * 渲染目标：RGB888 640x480x3，自绘原语（不依赖 overlay_render.c 的 static 函数）。
 *
 * 机制侧（定时器线程 + 快门触发链）为**设计+桩**：快门触发 API 在 A7C 2.03 未定位
 * （⑯ 偏移表快门触发 1U），QEMU 不验快门链，实机小样见 work/r7-device-verify.md；
 * 快门触发走函数指针桩 ivs_shutter_fn（默认记账，实机注入真触发），不虚构地址。
 */
#ifndef INTERVAL_SHOT_H
#define INTERVAL_SHOT_H

#include <stdint.h>

/* ---- 画布 ---- */
#define IVS_FB_W 640
#define IVS_FB_H 480

/* ---- 功能页几何（301/306/307 实测，见 notes §2 量测表）----
 * 顶栏 y0..45 全黑（面包屑+页码）；左竖条 x0..54 #111111（y46..423）；
 * 列表底 #222222 x55..639 y46..423；行带 53px 起 y=45+53k（第1页 5 行 y45..309，
 * 第2页 2 行 y45..150）；行分隔线 1px #444444 于 y=98+53k（被选中条压住不显）；
 * 选中条 #AA3300 填充 + #DD5500 1px 描边（fill y=47+53k..97+53k，覆盖分隔线）；
 * 读数行（预计拍摄时间）：2px #666666 线 y368..369 + 带 y370..423，文字 x68 起；
 * 底栏 y424..479 黑底（垃圾桶/?/MENU↩，与 R3 底栏同位 x474..623）。 */
#define IVS_TOPBAR_H        46
#define IVS_STRIP_W         55      /* 左竖条 x0..54 */
#define IVS_ROW_TOP         45      /* 行带顶 */
#define IVS_ROW_PITCH       53
#define IVS_ROW_H           53
#define IVS_ROW_BAND(bk)    (IVS_ROW_TOP + (bk) * IVS_ROW_PITCH)      /* 行带顶 y */
#define IVS_SEP_Y(bk)       (IVS_ROW_TOP + (bk) * IVS_ROW_PITCH + 53) /* 行分隔线 y */
#define IVS_BAR_X           55      /* 选中条 frame x55..639 */
#define IVS_BAR_W           585
#define IVS_ROW_LABEL_X     58
#define IVS_ROW_VALUE_XR    630     /* 值文字右对齐边 */
#define IVS_PAGE1_ROWS      5
#define IVS_PAGE2_ROWS      2
#define IVS_READOUT_TOP     370     /* 读数行带 y370..423 */
#define IVS_READOUT_BOT     424
#define IVS_READOUT_SEP_Y   368     /* 2px #666666 */
#define IVS_READOUT_TEXT_X  68
#define IVS_READOUT_CY      394
#define IVS_BAR_BOT_Y       424     /* 底栏顶（黑） */
#define IVS_CHEV_X          347     /* ▼/▲ 中心 x */
#define IVS_CHEV_DN_CY      311     /* ▼ 中心 y（第1页，压在 y310 分隔线上） */
#define IVS_CHEV_UP_CY      37      /* ▲ 中心 y（第2页） */
#define IVS_TRI_X           21      /* 左缘 ◀ 记号 x21..29 y224..245（两页同位，语义未注） */
#define IVS_TRI_Y0          224
#define IVS_TRI_Y1          245

/* ---- 弹层几何（263 partial-dialog 形态实测；点值行弹出、B64 单击=移动+ENTER+关闭）----
 * 弹窗框 x64..577 y9..470（1px #666666）；标题头 y10..72 黑；体 #333333 y73..403；
 * 选项行 50px 起 y=94+50k（行高 49，选中条 y=95+50k h=49）；行分隔 1px #444444 y=143+50k；
 * radio 中心 (102, 118+50k)：环 #BBBBBB Ø19，心 Ø8（当前值 #BB3300 / 其余 #AAAAAA）；
 * 选项文字 x126 起 #DDDDDD；弹层底栏 y404..469 黑（垃圾桶/?/MENU↩ x409..558）。 */
#define IVS_DLG_X           64
#define IVS_DLG_Y           9
#define IVS_DLG_W           514
#define IVS_DLG_H           462
#define IVS_DLG_HEAD_H      63      /* 标题头 y10..72 */
#define IVS_DLG_BODY_TOP    73
#define IVS_DLG_BODY_BOT    404     /* 底栏顶 */
#define IVS_POP_ROW_TOP     94
#define IVS_POP_ROW_PITCH   50
#define IVS_POP_ROW_H       49
#define IVS_POP_BAR_X       82
#define IVS_POP_BAR_W       473
#define IVS_POP_RADIO_CX    102
#define IVS_POP_RADIO_CY0   118
#define IVS_POP_TEXT_X      126
#define IVS_POP_BTN_Y       425
#define IVS_POP_MAX_ROWS    6       /* 弹层体容量（y94..403 ÷ 50px = 6 行；超表按 B65 空槽） */

/* ---- 配色（301/306/307/263 实测 + 批1/R1 口径互证）---- */
#define IVS_C_BLACK    0x000000u
#define IVS_C_STRIP    0x111111u   /* 左竖条 */
#define IVS_C_LISTBG   0x222222u   /* 列表/读数带底 */
#define IVS_C_WHITE    0xDDDDDDu   /* 标签/选中行值/读数文字 */
#define IVS_C_ORANGE   0xDD6600u   /* 非选中行值 */
#define IVS_C_SELFILL  0xAA3300u   /* 选中条填充 */
#define IVS_C_SELOUT   0xDD5500u   /* 选中条描边 */
#define IVS_C_SEP      0x444444u   /* 行分隔线 1px */
#define IVS_C_SEP2     0x666666u   /* 读数行分隔 2px / 弹窗框 */
#define IVS_C_DLGBODY  0x333333u   /* 弹层体 */
#define IVS_C_RADIO    0xBBBBBBu   /* radio 环 */
#define IVS_C_RADIODOT 0xBB3300u   /* radio 当前值心 */
#define IVS_C_RADIODIM 0xAAAAAAu   /* radio 非当前值心 */

/* ---- 行 id（hit_test 返回行 id / 弹层选项 id / 关闭区 / -1）---- */
enum {
    IVS_ROW_ENABLE = 0,   /* 间隔拍摄（开/关） */
    IVS_ROW_START,        /* 拍摄开始时间 */
    IVS_ROW_INTERVAL,     /* 拍摄间隔 */
    IVS_ROW_SHOTS,        /* 拍摄次数 */
    IVS_ROW_AE,           /* AE跟踪灵敏度 */
    IVS_ROW_SHUTTER,      /* 间隔内的快门类型（第 2 页） */
    IVS_ROW_PRIO,         /* 拍摄间隔优先（第 2 页） */
    IVS_ROW_N             /* 可交互行数 = 7 */
};
#define IVS_ROW_EST 7     /* 预计拍摄时间（只读计算值，读数行） */

#define IVS_HIT_NONE       (-1)
#define IVS_HIT_EST        7
#define IVS_HIT_NEXT       8     /* ▼ 翻页 */
#define IVS_HIT_PREV       9     /* ▲ 翻页 */
#define IVS_HIT_CLOSE      10    /* 关闭区（MENU↩ / 弹层外空白） */
#define IVS_HIT_POPUP_EMPTY 11   /* 弹层体空槽区（B65 按空白处理） */
#define IVS_HIT_POPUP_OPT0 30    /* 弹层选项 id = 30+k */

/* ---- 错误码（纪律照 fn_grid.h：一次一发、B10 冷却、fail-closed、B27 哨兵 32767 判 miss）---- */
#define IVS_OK            0
#define IVS_ERR_ARG      (-1)  /* 参数非法/未命中/哨兵坐标 */
#define IVS_ERR_EMPTY    (-2)  /* 弹层空槽空白处理（B65） */
#define IVS_ERR_CLOSED   (-3)  /* 页面不可见，fail-closed 状态不动 */
#define IVS_ERR_COOLDOWN (-4)  /* B10 300ms 冷却拒绝（ENTER 语义派发） */
#define IVS_ERR_STATE    (-5)  /* 调度状态机状态非法 */

#define IVS_B27_SENTINEL   32767 /* 坐标哨兵：越界/哨兵点一律 miss */
#define IVS_ENTER_COOLDOWN_MS 300u /* B10：ENTER 语义派发冷却（一次一发，无批量接口） */

/* ---- 调度状态机（定时器线程桩；freestanding 逻辑时钟=now_ms 入参）---- */
enum {
    IVS_SCHED_IDLE = 0,   /* 未启动 */
    IVS_SCHED_ARMED,      /* 已启动，等待拍摄开始时间到点 */
    IVS_SCHED_RUNNING,    /* 至少已触发 1 张 */
    IVS_SCHED_DONE,       /* 张数完成 */
    IVS_SCHED_STOPPED     /* 显式停止 */
};

/* 选项（弹层行）：label=显示文字；sec=对应秒数（非时间项 = -1） */
typedef struct { const char *label; int sec; } ivs_opt_t;

/* 快门触发桩签名：shot_no 从 1 起；返回 0=成功（实机注入真触发时同签名接线） */
typedef int (*ivs_shutter_fn_t)(void *ctx, unsigned shot_no, unsigned long long now_ms);

/* ---- 状态 ---- */
typedef struct {
    /* 可见性/光标/弹层 */
    int visible;                /* 0=页面关闭（fail-closed 拒点） */
    int page;                   /* 0=1/2（行 0..4）；1=2/2（行 5..6） */
    int cursor;                 /* 光标行 0..6 */
    int popup;                  /* -1=关；0..6=该行选项弹层开 */
    int popup_cursor;           /* 弹层高亮选项（点选即关，留作记账/截图） */
    /* 各行值（选项下标）+ 派生调度参数（测试可直接注入数值） */
    int values[IVS_ROW_N];
    unsigned interval_s;        /* 拍摄间隔（秒） */
    unsigned start_s;           /* 拍摄开始时间（秒） */
    unsigned shots;             /* 拍摄次数 */
    int prio;                   /* 拍摄间隔优先 0/1 */
    int est_mode;               /* 0=间隔×次数（任务书口径，默认）；1=(次数-1)×间隔（301 参照实测口径） */
    /* 调度状态机 */
    int sched;                  /* IVS_SCHED_* */
    unsigned shots_fired;
    unsigned long long t0_ms;
    unsigned long long next_ms;      /* 下一次触发时刻 */
    unsigned long long busy_until;   /* 快门占用（模拟曝光/写卡；实机接完成回调） */
    unsigned shot_busy_ms;           /* 单张占用时长（测试注入；默认 0） */
    /* ev 记账 */
    unsigned ev_open;
    unsigned ev_row;
    unsigned ev_popup;
    unsigned ev_select;
    unsigned ev_calc;
    unsigned ev_page;
    unsigned ev_close;
    unsigned ev_miss;
    unsigned ev_shutter;        /* ivs_shutter_fn 真正调用次数 */
    unsigned ev_skip;           /* 拍摄优先(关) 下因忙推迟的 tick 次数 */
    unsigned ev_est_clamp;      /* 预计时间溢出钳位次数 */
    unsigned ev_sched_start;
    unsigned ev_sched_stop;
    uint64_t now_ms;            /* 逻辑时钟（调用方喂真实时间） */
    char last_event[64];        /* 最近事件（内存字符串，无 stdio） */
} interval_shot_state_t;

/* ---- API（契约固定名；下方扩展项不与契约冲突） ---- */

/* 初始化：装载 301/306/307 设计转录的行/值（关/1秒/3秒/30/中/电子快门/关），
 * visible=1 page=0 cursor=0 popup=-1，调度 IDLE。 */
void interval_shot_init(interval_shot_state_t *s);

/* 自绘渲染到 RGB888 640*480*3（行优先）：功能页（301/306/307 形态）；
 * popup>=0 时叠 263 形态选项弹层（背景压暗 + 弹窗）。 */
void interval_shot_render(const interval_shot_state_t *s, unsigned char *rgb888);

/* 命中测试：返回行 id 0..6 / IVS_HIT_EST / IVS_HIT_NEXT / IVS_HIT_PREV /
 * IVS_HIT_CLOSE / IVS_HIT_POPUP_EMPTY / (IVS_HIT_POPUP_OPT0+k) / IVS_HIT_NONE。
 * B27 哨兵 32767 与越界坐标一律 IVS_HIT_NONE。 */
int interval_shot_hit_test(const interval_shot_state_t *s, int x, int y);

/* 点按：行=光标迁移+开弹层（ev_row/ev_popup）；弹层选项=B64 单击一次=移动+ENTER+
 * 关闭（ENTER 语义走 B10 冷却守卫，拒发则 fail-closed 状态不动）；弹层空槽=
 * B65 空白处理关闭；弹层外/关闭区=关弹层或关页面；只读读数行=ev_calc 记账。
 * 写 last_event。返回命中 id 或 IVS_ERR_*。 */
int interval_shot_tap(interval_shot_state_t *s, int x, int y, unsigned long long now_ms);

/* 调度 tick（逻辑时钟）：到点调 ivs_shutter_fn 记账/触发；拍摄间隔优先=开→网格
 * 到点必发（忙也发），关→忙则推迟（间隔延长）。返回本 tick 触发张数或 IVS_ERR_*。 */
int interval_shot_tick(interval_shot_state_t *s, unsigned long long now_ms);

/* ---- 扩展 API（可扩展不得改名：以上契约名固定） ---- */

/* 启动/停止调度（start 后首张 = now + 拍摄开始时间；间隔/次数从行值派生）。
 * interval_s==0 或 shots==0 一律 IVS_ERR_ARG（fail-closed，边界）。 */
int interval_shot_sched_start(interval_shot_state_t *s, unsigned long long now_ms);
int interval_shot_sched_stop(interval_shot_state_t *s, unsigned long long now_ms);

/* 值修改统一入口（弹层点选/测试注入同路）：row=行 id，opt=选项下标。
 * 同步派生 interval_s/start_s/shots/prio，并联动 ev_est_clamp（溢出钳位记账）。 */
int interval_shot_set_opt(interval_shot_state_t *s, int row, int opt);

/* 行选项表（供宿主走查/实机对表）：返回表指针，*n=选项数；非法行返回 0。 */
const ivs_opt_t *interval_shot_row_opts(int row, int *n);

/* 预计拍摄时间文本（只读计算值）："X时YY分ZZ秒"；est_mode 0=间隔×次数（任务书）、
 * 1=参照 301 口径 (次数-1)×间隔；>IVS_EST_CLAMP_S 钳位。纯函数不改状态。 */
void interval_shot_est_text(const interval_shot_state_t *s, char *buf, unsigned cap);

/* 快门触发桩接线：实机注入真触发函数；fn=NULL 恢复默认记账桩。 */
void interval_shot_set_shutter_fn(ivs_shutter_fn_t fn, void *ctx);

/* 默认记账桩计数（宿主自检回执；与 state.ev_shutter 同源口径核对用） */
unsigned ivs_shutter_stub_calls(void);

/* 预计时间钳位上限 999:59:59（秒）；溢出按上限显示并 ev_est_clamp++ */
#define IVS_EST_CLAMP_S 3599999ull

/* ---- 快门触发函数指针桩（实机注入真触发；默认=记账） ---- */
extern ivs_shutter_fn_t ivs_shutter_fn;
extern void *ivs_shutter_ctx;

#endif /* INTERVAL_SHOT_H */
