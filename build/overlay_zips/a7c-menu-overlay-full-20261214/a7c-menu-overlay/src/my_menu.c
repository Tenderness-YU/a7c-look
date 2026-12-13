/* my_menu.c — R4「我的菜单强化」核心模块（双栏选择器数据侧 + 自绘 UI）
 * 工程: a7c-menu-overlay（A7C 一代 2.03, mlv2 .mod 叠层）—— 批2 R4
 *
 * 设计参照（仅借设计与自绘代码；A7C II 二进制/地址/图形资源一律不平移）：
 *   pages/217 添加项目：选择项目（双栏选择器 7 分类 x 7 行/页, 页码 1/54, 双 ▼）
 *   pages/277 添加项目：选择位置（我的菜单1..6, 页码 k/6, 提示「添加到该位置。」）
 *   pages/18  从我的菜单显示 开关弹窗（实心盘/亮环单选）
 *   pages/17  我的菜单设置语境（顶栏/侧栏/列表行样式）
 * 几何/配色 PIL 量测：evidence/host-preview-r4/meas/（measure_r4*.py + measure_out*.txt）
 * 对照表：docs/走查表-R4.md。
 *
 * ★ freestanding 约束（见 my_menu.h 头注）：无 stdio/malloc/时钟/文件 IO；
 *   计时走 now_ms 入参差值记账；mm_persist 为纯内存桩+钩子；数据表 const 静态。
 *
 * 54 页候选条目数据（378 行）：设计转录，来源拆分见
 *   evidence/host-preview-r4/meas/mm_table_stats.txt（ref217 7 + menu-tree.json 302 + menu_data.h 69）。
 */
#include "my_menu.h"
#include "glyph_data.h"

/* ============ 基础工具（本地实现，零 libc 依赖） ============ */
static void mm_copy(void *dst, const void *src, unsigned n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    while (n >= 4) {   /* 4 字节块拷贝（freestanding 安全，ARM/x86 对齐无关） */
        d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = s[3];
        d += 4; s += 4; n -= 4;
    }
    while (n--) *d++ = *s++;
}

static unsigned mm_strlen(const char *s)
{
    unsigned n = 0;
    while (s[n]) ++n;
    return n;
}

static void mm_append(char *d, const char *s)
{
    unsigned n = mm_strlen(d);
    while (*s && n < MM_EV_STR - 1) d[n++] = *s++;
    d[n] = 0;
}

static void mm_append_u(char *d, unsigned v)
{
    char tmp[10];
    int t = 0;
    if (!v) { mm_append(d, "0"); return; }
    while (v) { tmp[t++] = (char)('0' + v % 10); v /= 10; }
    while (t) { char c[2]; c[0] = tmp[--t]; c[1] = 0; mm_append(d, c); }
}

static void mm_event(my_menu_state_t *s, const char *text)
{
    s->last_event[0] = 0;
    mm_append(s->last_event, text);
    s->ev_total++;
}

/* ============ 调色板（批1 口径 + 217/277/18/17 实测修正） ============ */
#define C_BLACK     0x000000
#define C_TOPBAR    0x444444   /* 217/277 顶栏实测 #444444 */
#define C_PANEL_L   0x111111   /* 选择器左栏实测 #111111 */
#define C_PANEL_R   0x222222   /* 右栏/列表实测 #222222 */
#define C_TEXT      0xDDDDDD   /* 右栏行文字实测 #DDDDDD */
#define C_TEXT_HI   0xBBBBBB   /* 选中标签文字实测 #BBBBBB */
#define C_TEXT_DIM  0x777777   /* 非选中标签实测 #777777 */
#define C_SEL       0xAA3300   /* 选中条填充（批1 口径，217 实测一致） */
#define C_SEL_EDGE  0xDD5500   /* 选中条 1px 描边实测 */
#define C_ORANGE    0xDD6600   /* 动作行 ▶ 实测 #DD6600 */
#define C_BADGE_ON  0xCC2233   /* 激活徽记实测 */
#define C_BADGE_OFF 0x441111   /* 非激活徽记实测 */
#define C_SEPLINE   0x444444   /* 列表行分隔线实测 */
#define C_SUBSEP    0x333333   /* 子页签列分隔实测 */
#define C_DLG_BG    0x333333   /* 弹窗面板实测 */
#define C_DLG_EDGE  0x666666   /* 弹窗描边实测 */
#define C_BTN_EDGE  0x555555   /* 弹窗按钮描边实测 */
#define C_LINE_TOP  0xBB3300   /* 277 右面板橙顶线实测 */
#define C_RADIO     0xBBBBBB   /* 18 圆钮实测 */
#define C_DARKTXT   0x111111

/* 217 图标块实测色（行 1..5）；行 6/7 参照无色块（U7），按任务书补绘暗色块 */
static const unsigned g_tile_color[MM_CAT_COUNT] = {
    0xCC2233, 0x441133, 0x331144, 0x113311, 0x332200, 0x223344, 0x332233
};

const char *const g_mm_cat_names[MM_CAT_COUNT] = {
    "影像质量/记录", "媒体", "文件", "照相模式", "拍摄模式", "快门/静音", "录音"
};

/* ============ 自绘渲染基元（思路同 overlay_render.c，模块内 static 副本） ============ */
#ifdef OV_MOD_BUILD
#define OV_DATA __attribute__((section(".text.ovdata"), used, aligned(4)))
#else
#define OV_DATA
#endif
OV_DATA static unsigned char g_fb[MM_FB_W * MM_FB_H * 3];
OV_DATA static int g_clip_x = MM_FB_W;

static void put_px(int x, int y, unsigned rgb, unsigned char a)
{
    unsigned char *p;
    if (x < 0 || x >= MM_FB_W || y < 0 || y >= MM_FB_H) return;
    if (x >= g_clip_x) return;
    p = &g_fb[(y * MM_FB_W + x) * 3];
    if (a == 255) {
        p[0] = (unsigned char)(rgb >> 16);
        p[1] = (unsigned char)(rgb >> 8);
        p[2] = (unsigned char)rgb;
    } else {
        p[0] = (unsigned char)((p[0] * (255 - a) + ((rgb >> 16) & 255) * a) / 255);
        p[1] = (unsigned char)((p[1] * (255 - a) + ((rgb >> 8) & 255) * a) / 255);
        p[2] = (unsigned char)((p[2] * (255 - a) + (rgb & 255) * a) / 255);
    }
}

static void fill_rect(int x, int y, int w, int h, unsigned rgb)
{
    int i, j;
    unsigned char r = (unsigned char)(rgb >> 16), g = (unsigned char)(rgb >> 8), b = (unsigned char)rgb;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > MM_FB_W) w = MM_FB_W - x;
    if (y + h > MM_FB_H) h = MM_FB_H - y;
    if (w <= 0 || h <= 0) return;
    if (g_clip_x < x) return;
    if (x + w > g_clip_x) w = g_clip_x - x;
    for (j = 0; j < h; ++j) {
        unsigned char *p = &g_fb[((y + j) * MM_FB_W + x) * 3];
        for (i = 0; i < w; ++i) {
            p[i * 3] = r; p[i * 3 + 1] = g; p[i * 3 + 2] = b;
        }
    }
}

static void fill_round_rect(int x, int y, int w, int h, int r, unsigned rgb)
{
    int i, j;
    for (j = 0; j < h; ++j) {
        for (i = 0; i < w; ++i) {
            int dx = (i < r) ? r - i : (i >= w - r) ? i - (w - r - 1) : 0;
            int dy = (j < r) ? r - j : (j >= h - r) ? j - (h - r - 1) : 0;
            if (dx * dx + dy * dy <= r * r + r)
                put_px(x + i, y + j, rgb, 255);
        }
    }
}

static void frame_rect(int x, int y, int w, int h, unsigned rgb)
{
    fill_rect(x, y, w, 1, rgb);
    fill_rect(x, y + h - 1, w, 1, rgb);
    fill_rect(x, y, 1, h, rgb);
    fill_rect(x + w - 1, y, 1, h, rgb);
}

/* ---- 文本（glyph_data.h 预渲染位图；非 Sony 字体） ---- */
static const glyph_rec_t *glyph_find(const glyph_font_t *f, unsigned cp)
{
    int lo = 0, hi = f->count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (f->recs[mid].cp == cp) return &f->recs[mid];
        if (f->recs[mid].cp < cp) lo = mid + 1;
        else hi = mid - 1;
    }
    return 0;
}

static int utf8_next(const char *s, unsigned *cp)
{
    const unsigned char *u = (const unsigned char *)s;
    if (u[0] < 0x80) { *cp = u[0]; return u[0] ? 1 : 0; }
    if ((u[0] & 0xE0) == 0xC0) { *cp = ((u[0] & 0x1F) << 6) | (u[1] & 0x3F); return 2; }
    if ((u[0] & 0xF0) == 0xE0) {
        *cp = ((u[0] & 0x0F) << 12) | ((u[1] & 0x3F) << 6) | (u[2] & 0x3F);
        return 3;
    }
    if ((u[0] & 0xF8) == 0xF0) {
        *cp = ((u[0] & 7) << 18) | ((u[1] & 0x3F) << 12) | ((u[2] & 0x3F) << 6) | (u[3] & 0x3F);
        return 4;
    }
    *cp = '?';
    return 1;
}

static int text_width(const glyph_font_t *f, const char *s)
{
    int w = 0;
    unsigned cp;
    while (*s) {
        int n = utf8_next(s, &cp);
        const glyph_rec_t *g = glyph_find(f, cp);
        w += g ? g->adv : f->asc;
        s += n;
    }
    return w;
}

static void draw_text(const glyph_font_t *f, const char *s, int x, int ytop, unsigned rgb)
{
    unsigned cp;
    while (*s) {
        int n = utf8_next(s, &cp);
        const glyph_rec_t *g = glyph_find(f, cp);
        if (g) {
            const unsigned char *bmp = f->blob + g->off;
            int i, j;
            for (j = 0; j < g->h; ++j)
                for (i = 0; i < g->w; ++i)
                    put_px(x + g->xoff + i, ytop + g->yoff + j, rgb, bmp[j * g->w + i]);
            x += g->adv;
        } else {
            x += f->asc;
        }
        s += n;
    }
}

static void draw_text_right(const glyph_font_t *f, const char *s, int xright, int ytop, unsigned rgb)
{
    draw_text(f, s, xright - text_width(f, s), ytop, rgb);
}

/* 按最大宽度截断（UTF-8 边界 + 省略号），输出到 buf
 * 集成期修复（2026-12-13 lead）：原实现"删尾字+补…"两步对"…"自身是恒等操作，
 * 名字需 ≥2 步截断时宽度永不收敛 → 死循环（page3「自动像素映射为关，则必须」实测卡死）。
 * 现改为在原名上前移边界重建前缀+省略号，每步 n 严格递减，必然终止。 */
static void trunc_name(const char *name, const glyph_font_t *f, int maxw, char *buf, unsigned cap)
{
    unsigned n = 0;
    while (name[n] && n < cap - 4) { buf[n] = name[n]; ++n; }
    buf[n] = 0;
    if (text_width(f, buf) <= maxw) return;
    while (n > 4) {
        unsigned k = 0;
        while (n > 0 && ((unsigned char)name[n - 1] & 0xC0) == 0x80) --n;
        if (n > 0) --n;
        while (k < n && k < cap - 4) { buf[k] = name[k]; ++k; }
        buf[k++] = '\xE2'; buf[k++] = '\x80'; buf[k++] = '\xA6'; /* … */
        buf[k] = 0;
        if (text_width(f, buf) <= maxw) return;
    }
    buf[0] = '\xE2'; buf[1] = '\x80'; buf[2] = '\xA6'; buf[3] = 0;
}

/* ---- 自绘图标（近似 Sony 风格；不平移任何资源） ---- */
static void draw_chevron(int cx, int cy, int down, unsigned rgb)
{
    int i, j;
    for (j = 0; j < 9; ++j) {
        int half = down ? (8 - j) : j;
        for (i = -half; i <= half; ++i)
            put_px(cx + i, cy - 4 + j, rgb, 255);
    }
}

static void draw_right_tri(int x, int cy, int size, unsigned rgb)
{
    int i, j;
    for (j = -size; j <= size; ++j) {
        int w = size - (j < 0 ? -j : j) * size / (size + 1);
        for (i = 0; i < w; ++i)
            put_px(x + i, cy + j, rgb, 255);
    }
}

static void draw_radio_disc(int cx, int cy, unsigned rgb)      /* 18 实测：未选=实心盘 */
{
    int i, j;
    for (j = -11; j <= 11; ++j)
        for (i = -11; i <= 11; ++i)
            if (i * i + j * j <= 121)
                put_px(cx + i, cy + j, rgb, 255);
}

static void draw_radio_ring(int cx, int cy, unsigned ring, unsigned hole)  /* 选中=亮环 */
{
    int i, j;
    for (j = -11; j <= 11; ++j)
        for (i = -11; i <= 11; ++i) {
            int d = i * i + j * j;
            if (d <= 121 && d >= 36)
                put_px(cx + i, cy + j, ring, 255);
            else if (d < 36)
                put_px(cx + i, cy + j, hole, 255);
        }
}

/* 217 图标块图案（自绘近似）：0 相机+卡 1 图片 2 AF·MF 字标 3 地球 4 公文包 5 快门 6 麦克 */
static void tile_icon(int kind, int cx, int cy, unsigned rgb)
{
    int i, j;
    switch (kind) {
    case 0: /* 相机 + 记录卡 */
        fill_round_rect(cx - 14, cy - 8, 20, 15, 2, rgb);
        fill_rect(cx - 8, cy - 11, 9, 3, rgb);
        fill_rect(cx - 10, cy - 4, 7, 7, C_DARKTXT);
        fill_rect(cx + 7, cy + 2, 10, 8, rgb);
        break;
    case 1: /* 图片（山形） */
        fill_round_rect(cx - 14, cy - 11, 27, 22, 2, rgb);
        fill_rect(cx - 12, cy + 5, 23, 3, C_DARKTXT);
        for (j = 0; j < 10; ++j)
            for (i = -j; i <= 0; ++i)
                put_px(cx - 2 + i, cy + 4 - j, C_DARKTXT, 255);
        for (j = 0; j < 7; ++j)
            for (i = 0; i <= j; ++i)
                put_px(cx + 5 + i, cy + 4 - j, C_DARKTXT, 255);
        break;
    case 2: /* AF·MF 字标 */
        draw_text(FONT_SM, "AF", cx - 12, cy - 11, rgb);
        draw_text(FONT_SM, "MF", cx - 2, cy + 1, rgb);
        break;
    case 3: /* 地球 */
        for (j = -10; j <= 10; ++j)
            for (i = -10; i <= 10; ++i)
                if (i * i + j * j <= 100 && i * i + j * j >= 58)
                    put_px(cx + i, cy + j, rgb, 255);
        for (i = -10; i <= 10; ++i) put_px(cx + i, cy, rgb, 255);
        for (j = -6; j <= 6; ++j) put_px(cx, cy + j, rgb, 255);
        break;
    case 4: /* 公文包 */
        fill_round_rect(cx - 13, cy - 6, 26, 17, 2, rgb);
        fill_rect(cx - 5, cy - 11, 10, 5, rgb);
        fill_rect(cx - 3, cy - 9, 6, 3, C_DARKTXT);
        fill_rect(cx - 13, cy, 26, 2, C_DARKTXT);
        break;
    case 5: /* 快门（补绘，参照无色块行） */
        for (j = -10; j <= 10; ++j)
            for (i = -10; i <= 10; ++i)
                if (i * i + j * j <= 100 && i * i + j * j >= 30)
                    put_px(cx + i, cy + j, rgb, 255);
        for (j = -4; j <= 4; ++j) {
            int w = 4 - (j < 0 ? -j : j) * 4 / 5;
            for (i = -w; i <= w; ++i) put_px(cx + i, cy + j, C_DARKTXT, 255);
        }
        break;
    default: /* 麦克（补绘） */
        fill_round_rect(cx - 5, cy - 12, 10, 16, 5, rgb);
        for (j = -4; j <= 6; ++j)
            for (i = -8; i <= 8; ++i)
                if (i * i + j * j >= 42 && i * i + j * j <= 80 && j > -8)
                    put_px(cx + i, cy + j, rgb, 255);
        fill_rect(cx - 1, cy + 4, 3, 8, rgb);
        fill_rect(cx - 5, cy + 11, 11, 2, rgb);
        break;
    }
}

/* 右栏条目小图标（18px 槽）：1 相机 2 录影（参照 217 文件格式双态形态） */
static void row_icon(int x, int cy, int kind, unsigned rgb)
{
    int i, j;
    if (kind == 1) {
        fill_round_rect(x, cy - 8, 16, 13, 2, rgb);
        fill_rect(x + 4, cy - 11, 8, 3, rgb);
        fill_rect(x + 5, cy - 5, 6, 5, C_DARKTXT);   /* 镜头暗孔（参照 217 行2 图标为纯白单色） */
    } else if (kind == 2) {
        fill_rect(x, cy - 7, 10, 12, rgb);
        for (j = -5; j <= 5; j += 2)
            for (i = 0; i < 5 - (j < 0 ? -j : j) / 2; ++i)
                put_px(x + 11 + i, cy + j, rgb, 255);
    }
}

static void draw_badge(int x, int y, int w, int h, unsigned bg, unsigned fg, int num, int r)
{
    char d[2];
    fill_round_rect(x, y, w, h, r, bg);
    d[0] = (char)('0' + num); d[1] = 0;
    draw_text(FONT_MD, d, x + w / 2 - 6, y + (h - FONT_MD->line_h) / 2 + 1, fg);
}

/* 底栏图标（自绘近似）：拨盘/拨杆、垃圾桶、MENU 框、返回箭头 */
static void icon_fan(int cx, int cy, unsigned rgb)
{
    int i, j;
    for (j = -8; j <= 8; ++j) {
        int w = 8 - (j < 0 ? -j : j) * 8 / 9;
        for (i = -w; i <= w; ++i)
            if (i * i + j * j <= 70)
                put_px(cx + i, cy + j, rgb, 255);
    }
    for (i = -8; i <= 8; ++i) put_px(cx + i, cy + 3, C_BLACK, 255);
}

static void icon_bin(int x, int cy, unsigned rgb)
{
    fill_round_rect(x, cy - 9, 16, 20, 2, rgb);
    fill_rect(x + 2, cy - 5, 12, 2, C_BLACK);
    fill_rect(x + 2, cy - 1, 12, 2, C_BLACK);
    fill_rect(x + 2, cy + 3, 12, 2, C_BLACK);
    fill_rect(x + 4, cy - 13, 8, 3, rgb);
}

static void icon_menu_box(int x, int cy, unsigned rgb)
{
    /* SM「MENU」56px 宽（字形库最小档）；参照为 ~31px 小字白框——自绘偏宽，见走查表 */
    fill_round_rect(x, cy - 10, 60, 20, 3, rgb);
    draw_text(FONT_SM, "MENU", x + 2, cy - FONT_SM->line_h / 2, C_BLACK);
}

static void icon_return(int cx, int cy, unsigned rgb)
{
    int i, j;
    for (i = -8; i <= 6; ++i) put_px(cx + i, cy + 6, rgb, 255);
    for (j = -6; j <= 6; ++j) put_px(cx - 8, cy + j, rgb, 255);
    for (j = 0; j <= 6; ++j)
        for (i = 0; i <= j; ++i)
            put_px(cx - 8 + i, cy - 6 + j, rgb, 255);
}

/* ============ 候选条目表（54 页全量数据；meas/gen_r4_data.py 生成注入） ============ */
/* GENERATED by evidence/host-preview-r4/meas/gen_r4_data.py
 * 54 页 x 7 行 = 378 条候选（设计转录；来源拆分见 mm_table_stats.txt） */
const mm_candidate_t g_mm_candidates[MM_CANDIDATE_COUNT] = {
    {"JPEG/HEIF切换", 0, 0, 1}, /*   0 影像质量/记录 ref217 */
    {"文件格式", 0, 1, 1}, /*   1 影像质量/记录 ref217 */
    {"RAW文件类型", 0, 0, 1}, /*   2 影像质量/记录 ref217 */
    {"JPEG影像质量", 0, 0, 1}, /*   3 影像质量/记录 ref217 */
    {"JPEG影像尺寸", 0, 0, 1}, /*   4 影像质量/记录 ref217 */
    {"纵横比", 0, 0, 1}, /*   5 影像质量/记录 ref217 */
    {"文件格式", 0, 2, 1}, /*   6 影像质量/记录 ref217 */
    {"白摄模式", 0, 0, 1}, /*   7 影像质量/记录 tree */
    {"创意外观", 0, 0, 1}, /*   8 影像质量/记录 tree */
    {"汽车/火车", 0, 0, 1}, /*   9 影像质量/记录 tree */
    {"阴影", 0, 0, 1}, /*  10 影像质量/记录 tree */
    {"水中自动", 0, 0, 1}, /*  11 影像质量/记录 tree */
    {"动态影像设置", 0, 0, 1}, /*  12 影像质量/记录 tree */
    {"长时曝光降噪", 0, 0, 1}, /*  13 影像质量/记录 tree */
    {"影像尺寸", 0, 0, 1}, /*  14 影像质量/记录 tree */
    {"精细", 0, 0, 1}, /*  15 影像质量/记录 tree */
    {"高巧0降噪", 0, 0, 1}, /*  16 影像质量/记录 tree */
    {"扌〔HLG静态影像", 0, 0, 1}, /*  17 影像质量/记录 tree */
    {"色彩空间", 0, 0, 1}, /*  18 影像质量/记录 tree */
    {"向2姓选择REC文偉夹", 0, 0, 1}, /*  19 影像质量/记录 tree */
    {"自动像素映射为关，则必须", 0, 0, 1}, /*  20 影像质量/记录 tree */
    {"m影像稳定", 0, 0, 1}, /*  21 影像质量/记录 tree */
    {"网格线类型", 0, 0, 1}, /*  22 影像质量/记录 tree */
    {"旦曰一", 0, 0, 1}, /*  23 影像质量/记录 tree */
    {"纵横标记", 0, 0, 1}, /*  24 影像质量/记录 tree */
    {"纵横标记类型", 0, 0, 1}, /*  25 影像质量/记录 tree */
    {"纵横标记透明度", 0, 0, 1}, /*  26 影像质量/记录 tree */
    {"多重", 0, 0, 1}, /*  27 影像质量/记录 tree */
    {"外置闪光灯设置", 0, 0, 1}, /*  28 影像质量/记录 tree */
    {"@闪光灯", 0, 0, 1}, /*  29 影像质量/记录 tree */
    {"斑马线水平", 0, 0, 1}, /*  30 影像质量/记录 tree */
    {"被摄体检测框显示", 0, 0, 1}, /*  31 影像质量/记录 tree */
    {"DRO", 0, 0, 1}, /*  32 影像质量/记录 tree */
    {"隹沩框", 0, 0, 1}, /*  33 影像质量/记录 tree */
    {"峰值色彩", 0, 0, 1}, /*  34 影像质量/记录 tree */
    {"影像顺序", 0, 0, 1}, /*  35 影像质量/记录 tree */
    {"向2分级", 0, 0, 1}, /*  36 影像质量/记录 tree */
    {"$JPEG/HEIF切换", 0, 0, 1}, /*  37 影像质量/记录 tree */
    {"裁切", 0, 0, 1}, /*  38 影像质量/记录 tree */
    {"纵横标记显示", 0, 0, 1}, /*  39 影像质量/记录 tree */
    {"显示指定时日的影像", 0, 0, 1}, /*  40 影像质量/记录 tree */
    {"m捃影像跳转设置", 0, 0, 1}, /*  41 影像质量/记录 tree */
    {"影像索引", 0, 0, 1}, /*  42 影像质量/记录 tree */
    {"影像跳转设置", 0, 0, 1}, /*  43 影像质量/记录 tree */
    {"长时间曝光NR", 0, 1, 1}, /*  44 影像质量/记录 md */
    {"高ISO降噪NR", 0, 1, 1}, /*  45 影像质量/记录 md */
    {"创意风格", 0, 1, 1}, /*  46 影像质量/记录 md */
    {"DRO/自动HDR", 0, 1, 1}, /*  47 影像质量/记录 md */
    {"黑电子电平", 0, 0, 1}, /*  48 影像质量/记录 md */
    {"格式化", 1, 0, 1}, /*  49 媒体 tree */
    {"日里", 1, 0, 1}, /*  50 媒体 tree */
    {"飞机", 1, 0, 1}, /*  51 媒体 tree */
    {"自定义", 1, 0, 1}, /*  52 媒体 tree */
    {"XAVCSHD", 1, 0, 1}, /*  53 媒体 tree */
    {"显示媒体信息", 1, 0, 1}, /*  54 媒体 tree */
    {"皇格式化", 1, 0, 1}, /*  55 媒体 tree */
    {"写入序列号", 1, 0, 1}, /*  56 媒体 tree */
    {"PTC信息", 1, 0, 1}, /*  57 媒体 tree */
    {"拍摄设置存储", 1, 0, 1}, /*  58 媒体 tree */
    {"睏拍摄设置存储", 1, 0, 1}, /*  59 媒体 tree */
    {"自动像素映射", 1, 0, 1}, /*  60 媒体 tree */
    {"无存储卡时释放快门", 1, 0, 1}, /*  61 媒体 tree */
    {"黄金分割", 1, 0, 1}, /*  62 媒体 tree */
    {"设置效果关", 1, 0, 1}, /*  63 媒体 tree */
    {"中间", 1, 0, 1}, /*  64 媒体 tree */
    {"强制闪光", 1, 0, 1}, /*  65 媒体 tree */
    {"@颜色/色调", 1, 0, 1}, /*  66 媒体 tree */
    {"氵贝", 1, 0, 1}, /*  67 媒体 tree */
    {"无限制", 1, 0, 1}, /*  68 媒体 tree */
    {"厶匕", 1, 0, 1}, /*  69 媒体 tree */
    {"播放目标", 1, 0, 1}, /*  70 媒体 tree */
    {"保护", 1, 0, 1}, /*  71 媒体 tree */
    {"观看", 1, 0, 1}, /*  72 媒体 tree */
    {"卡槽选择", 1, 1, 1}, /*  73 媒体 md */
    {"记录静止影像", 1, 1, 1}, /*  74 媒体 md */
    {"记录动态影像", 1, 1, 1}, /*  75 媒体 md */
    {"切换媒体", 1, 1, 1}, /*  76 媒体 md */
    {"修复影像数据库", 1, 0, 1}, /*  77 媒体 md */
    {"格式化卡", 1, 0, 1}, /*  78 媒体 md */
    {"空槽释放快门", 1, 1, 1}, /*  79 媒体 md */
    {"白摄模式", 1, 0, 1}, /*  80 媒体 tree */
    {"创意外观", 1, 0, 1}, /*  81 媒体 tree */
    {"汽车/火车", 1, 0, 1}, /*  82 媒体 tree */
    {"阴影", 1, 0, 1}, /*  83 媒体 tree */
    {"当前文件夹", 2, 0, 1}, /*  84 文件 tree */
    {"变更", 2, 0, 1}, /*  85 文件 tree */
    {"磊/变更", 2, 0, 1}, /*  86 文件 tree */
    {"文件类型", 2, 0, 1}, /*  87 文件 tree */
    {"淵文件类型", 2, 0, 1}, /*  88 文件 tree */
    {"蚓曼和快设置", 2, 0, 1}, /*  89 文件 tree */
    {"四未压缩", 2, 0, 1}, /*  90 文件 tree */
    {"皇文件/文件夹设置", 2, 0, 1}, /*  91 文件 tree */
    {"向2选择REC文件夹", 2, 0, 1}, /*  92 文件 tree */
    {"新文件夹", 2, 0, 1}, /*  93 文件 tree */
    {"版权信息", 2, 0, 1}, /*  94 文件 tree */
    {"向2姓选择REC文件夹", 2, 0, 1}, /*  95 文件 tree */
    {"景国调出拍设冒", 2, 0, 1}, /*  96 文件 tree */
    {"网格线显示", 2, 0, 1}, /*  97 文件 tree */
    {"方形网格", 2, 0, 1}, /*  98 文件 tree */
    {"标记显示", 2, 0, 1}, /*  99 文件 tree */
    {"整个屏幕平均", 2, 0, 1}, /* 100 文件 tree */
    {"仅环境光", 2, 0, 1}, /* 101 文件 tree */
    {"望斑马线显示", 2, 0, 1}, /* 102 文件 tree */
    {"文件/文件夹设置", 2, 0, 1}, /* 103 文件 tree */
    {"泖图片配置文件", 2, 0, 1}, /* 104 文件 tree */
    {"均衡", 2, 0, 1}, /* 105 文件 tree */
    {"一相机内功能介绍", 2, 0, 1}, /* 106 文件 tree */
    {"业小", 2, 0, 1}, /* 107 文件 tree */
    {"按两次删除", 2, 0, 1}, /* 108 文件 tree */
    {"辶幻灯片播放", 2, 0, 1}, /* 109 文件 tree */
    {"文件序号", 2, 0, 1}, /* 110 文件 md */
    {"静止影像文件名", 2, 0, 1}, /* 111 文件 md */
    {"动态影像文件名", 2, 0, 1}, /* 112 文件 md */
    {"文件夹选择", 2, 0, 1}, /* 113 文件 md */
    {"文件名", 2, 0, 1}, /* 114 文件 md */
    {"版本", 2, 0, 1}, /* 115 文件 md */
    {"法律信息", 2, 0, 1}, /* 116 文件 md */
    {"格式化", 2, 0, 1}, /* 117 文件 md */
    {"水中自动", 2, 0, 1}, /* 118 文件 tree */
    {"程序偏移", 3, 0, 1}, /* 119 照相模式 tree */
    {"对焦包围", 3, 0, 1}, /* 120 照相模式 tree */
    {"对焦包围设置", 3, 0, 1}, /* 121 照相模式 tree */
    {"对焦包围顺序", 3, 0, 1}, /* 122 照相模式 tree */
    {"曝光平滑", 3, 0, 1}, /* 123 照相模式 tree */
    {"对焦包围保存目的地", 3, 0, 1}, /* 124 照相模式 tree */
    {"磊/0变更", 3, 0, 1}, /* 125 照相模式 tree */
    {"白平衡模式", 3, 0, 1}, /* 126 照相模式 tree */
    {"A-B:", 3, 0, 1}, /* 127 照相模式 tree */
    {"G-M:", 3, 0, 1}, /* 128 照相模式 tree */
    {"日光", 3, 0, 1}, /* 129 照相模式 tree */
    {"色温/氵虑光片", 3, 0, 1}, /* 130 照相模式 tree */
    {"触屏AE", 3, 0, 1}, /* 131 照相模式 tree */
    {"缩时摄影设置", 3, 0, 1}, /* 132 照相模式 tree */
    {"超精细", 3, 0, 1}, /* 133 照相模式 tree */
    {"镜头补偿", 3, 0, 1}, /* 134 照相模式 tree */
    {"戈自动/场景选择", 3, 0, 1}, /* 135 照相模式 tree */
    {"阶段曝光设置", 3, 0, 1}, /* 136 照相模式 tree */
    {"AE跟踪灵敏度", 3, 0, 1}, /* 137 照相模式 tree */
    {"@照相模式", 3, 0, 1}, /* 138 照相模式 tree */
    {"实时取景显示设置", 3, 0, 1}, /* 139 照相模式 tree */
    {"对角+方形网格", 3, 0, 1}, /* 140 照相模式 tree */
    {"曝光效果", 3, 0, 1}, /* 141 照相模式 tree */
    {"曝光设置+闪光", 3, 0, 1}, /* 142 照相模式 tree */
    {"仅曝光设置", 3, 0, 1}, /* 143 照相模式 tree */
    {"曝光", 3, 0, 1}, /* 144 照相模式 tree */
    {"口口", 3, 0, 1}, /* 145 照相模式 tree */
    {"曝光时间", 3, 0, 1}, /* 146 照相模式 tree */
    {"VIEV", 3, 0, 1}, /* 147 照相模式 tree */
    {"曝光补偿", 3, 0, 1}, /* 148 照相模式 tree */
    {"氵贝曝光标准调整", 3, 0, 1}, /* 149 照相模式 tree */
    {"曝光步级", 3, 0, 1}, /* 150 照相模式 tree */
    {"测光", 3, 0, 1}, /* 151 照相模式 tree */
    {"测光模式", 3, 0, 1}, /* 152 照相模式 tree */
    {"多重测光人脸优先", 3, 0, 1}, /* 153 照相模式 tree */
    {"濞点测光点", 3, 0, 1}, /* 154 照相模式 tree */
    {"快门AEL", 3, 0, 1}, /* 155 照相模式 tree */
    {"强光", 3, 0, 1}, /* 156 照相模式 tree */
    {"泖点测光点", 3, 0, 1}, /* 157 照相模式 tree */
    {"点测光点", 3, 0, 1}, /* 158 照相模式 tree */
    {"闪光补偿", 3, 0, 1}, /* 159 照相模式 tree */
    {"氵贝曝光补偿设置", 3, 0, 1}, /* 160 照相模式 tree */
    {"低速同步", 3, 0, 1}, /* 161 照相模式 tree */
    {"曝光/颜色", 3, 0, 1}, /* 162 照相模式 tree */
    {"曝光标准调整", 3, 0, 1}, /* 163 照相模式 tree */
    {"湖白平衡模式", 3, 0, 1}, /* 164 照相模式 tree */
    {"泖曝光补偿设置", 3, 0, 1}, /* 165 照相模式 tree */
    {"人无线闪光灯", 3, 0, 1}, /* 166 照相模式 tree */
    {"AWB优先级设置", 3, 0, 1}, /* 167 照相模式 tree */
    {"泖快门AWB锁定", 3, 0, 1}, /* 168 照相模式 tree */
    {"AWB优先级讠", 3, 0, 1}, /* 169 照相模式 tree */
    {"全部时/劬作", 3, 0, 1}, /* 170 照相模式 tree */
    {"新登记", 3, 0, 1}, /* 171 照相模式 tree */
    {"放筛选条件", 3, 0, 1}, /* 172 照相模式 tree */
    {"删除确认画面", 3, 0, 1}, /* 173 照相模式 tree */
    {"播放选项", 3, 0, 1}, /* 174 照相模式 tree */
    {"照相模式", 3, 1, 1}, /* 175 照相模式 md */
    {"白平衡阶段曝光", 3, 0, 1}, /* 176 照相模式 md */
    {"DRO阶段曝光", 3, 0, 1}, /* 177 照相模式 md */
    {"ISO", 3, 1, 1}, /* 178 照相模式 md */
    {"ISO范围", 3, 1, 1}, /* 179 照相模式 md */
    {"自动ISO最小快门速度", 3, 1, 1}, /* 180 照相模式 md */
    {"曝光补偿(转盘)", 3, 0, 1}, /* 181 照相模式 md */
    {"色温/滤光片", 3, 1, 1}, /* 182 照相模式 md */
    {"优先设定(人物)", 3, 1, 1}, /* 183 照相模式 md */
    {"测光阶段曝光", 3, 0, 1}, /* 184 照相模式 md */
    {"高光重点测光", 3, 1, 1}, /* 185 照相模式 md */
    {"AE-L", 3, 0, 1}, /* 186 照相模式 md */
    {"对比度", 3, 1, 1}, /* 187 照相模式 md */
    {"高光", 3, 1, 1}, /* 188 照相模式 md */
    {"阴影", 3, 1, 1}, /* 189 照相模式 md */
    {"褪色", 3, 1, 1}, /* 190 照相模式 md */
    {"饱和度", 3, 1, 1}, /* 191 照相模式 md */
    {"锐度", 3, 1, 1}, /* 192 照相模式 md */
    {"清晰度", 3, 1, 1}, /* 193 照相模式 md */
    {"软键自定义", 3, 0, 1}, /* 194 照相模式 md */
    {"动态影像设置", 3, 0, 1}, /* 195 照相模式 tree */
    {"单张拍摄", 4, 0, 1}, /* 196 拍摄模式 tree */
    {"拍摄张数", 4, 0, 1}, /* 197 拍摄模式 tree */
    {"拍摄间隔", 4, 0, 1}, /* 198 拍摄模式 tree */
    {"拍摄", 4, 0, 1}, /* 199 拍摄模式 tree */
    {"单次AF", 4, 0, 1}, /* 200 拍摄模式 tree */
    {"自动AF", 4, 0, 1}, /* 201 拍摄模式 tree */
    {"DMF", 4, 0, 1}, /* 202 拍摄模式 tree */
    {"手动对焦", 4, 0, 1}, /* 203 拍摄模式 tree */
    {"识别目标", 4, 0, 1}, /* 204 拍摄模式 tree */
    {"动物/鸟类", 4, 0, 1}, /* 205 拍摄模式 tree */
    {"阴天", 4, 0, 1}, /* 206 拍摄模式 tree */
    {"拍摄期间的触摸功能", 4, 0, 1}, /* 207 拍摄模式 tree */
    {"触碰对焦", 4, 0, 1}, /* 208 拍摄模式 tree */
    {"触碰跟踪", 4, 0, 1}, /* 209 拍摄模式 tree */
    {"AF中的被摄体识别", 4, 0, 1}, /* 210 拍摄模式 tree */
    {"Log拍摄设置", 4, 0, 1}, /* 211 拍摄模式 tree */
    {"Proxy设置", 4, 0, 1}, /* 212 拍摄模式 tree */
    {"sRGB", 4, 0, 1}, /* 213 拍摄模式 tree */
    {"注册自定义拍摄设置", 4, 0, 1}, /* 214 拍摄模式 tree */
    {"景睏调出拍摄设置", 4, 0, 1}, /* 215 拍摄模式 tree */
    {"景调出拍摄设置", 4, 0, 1}, /* 216 拍摄模式 tree */
    {"注册自定义拍设置", 4, 0, 1}, /* 217 拍摄模式 tree */
    {"戈间隔拍摄功能", 4, 0, 1}, /* 218 拍摄模式 tree */
    {"间隔拍摄功能", 4, 0, 1}, /* 219 拍摄模式 tree */
    {"目标功能设置", 4, 0, 1}, /* 220 拍摄模式 tree */
    {"如果在目标功能设置中", 4, 0, 1}, /* 221 拍摄模式 tree */
    {"AF光圈驱动", 4, 0, 1}, /* 222 拍摄模式 tree */
    {"非目标", 4, 0, 1}, /* 223 拍摄模式 tree */
    {"间隔拍摄", 4, 0, 1}, /* 224 拍摄模式 tree */
    {"拍摄开始时间", 4, 0, 1}, /* 225 拍摄模式 tree */
    {"拍摄次数", 4, 0, 1}, /* 226 拍摄模式 tree */
    {"拍摄间隔优先", 4, 0, 1}, /* 227 拍摄模式 tree */
    {"变焦", 4, 0, 1}, /* 228 拍摄模式 tree */
    {"变焦范围", 4, 0, 1}, /* 229 拍摄模式 tree */
    {"自定义键变焦速度", 4, 0, 1}, /* 230 拍摄模式 tree */
    {"遥控变焦速度", 4, 0, 1}, /* 231 拍摄模式 tree */
    {"仅光学变焦", 4, 0, 1}, /* 232 拍摄模式 tree */
    {"三等分线网格", 4, 0, 1}, /* 233 拍摄模式 tree */
    {"拍摄显示", 4, 0, 1}, /* 234 拍摄模式 tree */
    {"实时取景显示", 4, 0, 1}, /* 235 拍摄模式 tree */
    {"泖SO范围限制", 4, 0, 1}, /* 236 拍摄模式 tree */
    {"BULB定时器", 4, 0, 1}, /* 237 拍摄模式 tree */
    {"BIJLB定时器设置", 4, 0, 1}, /* 238 拍摄模式 tree */
    {"对焦点联动", 4, 0, 1}, /* 239 拍摄模式 tree */
    {"闪光模式", 4, 0, 1}, /* 240 拍摄模式 tree */
    {"注册闪光灯拍摄设置", 4, 0, 1}, /* 241 拍摄模式 tree */
    {"后帘同步闪光", 4, 0, 1}, /* 242 拍摄模式 tree */
    {"动态范围优化", 4, 0, 1}, /* 243 拍摄模式 tree */
    {"距交叉AF等级", 4, 0, 1}, /* 244 拍摄模式 tree */
    {"AF辅助照明", 4, 0, 1}, /* 245 拍摄模式 tree */
    {"单冫欠AF", 4, 0, 1}, /* 246 拍摄模式 tree */
    {"交叉AF等级", 4, 0, 1}, /* 247 拍摄模式 tree */
    {"山《AF辅助照明", 4, 0, 1}, /* 248 拍摄模式 tree */
    {"AI对焦模式", 4, 0, 1}, /* 249 拍摄模式 tree */
    {"对交叉AF等级", 4, 0, 1}, /* 250 拍摄模式 tree */
    {"预先AF", 4, 0, 1}, /* 251 拍摄模式 tree */
    {"预先", 4, 0, 1}, /* 252 拍摄模式 tree */
    {"初换垂直和水平AF区", 4, 0, 1}, /* 253 拍摄模式 tree */
    {"对焦边框颜色", 4, 0, 1}, /* 254 拍摄模式 tree */
    {"AF区域注册功能", 4, 0, 1}, /* 255 拍摄模式 tree */
    {"删除注册的AF区域", 4, 0, 1}, /* 256 拍摄模式 tree */
    {"AF区域自动清除", 4, 0, 1}, /* 257 拍摄模式 tree */
    {"AI对焦区域", 4, 0, 1}, /* 258 拍摄模式 tree */
    {"只对焦区域限制", 4, 0, 1}, /* 259 拍摄模式 tree */
    {"初相位检测区域", 4, 0, 1}, /* 260 拍摄模式 tree */
    {"对焦点的循环", 4, 0, 1}, /* 261 拍摄模式 tree */
    {"AF边框移动距离", 4, 0, 1}, /* 262 拍摄模式 tree */
    {"不循环", 4, 0, 1}, /* 263 拍摄模式 tree */
    {"AI跟踪时的区域显示", 4, 0, 1}, /* 264 拍摄模式 tree */
    {"对焦点的循", 4, 0, 1}, /* 265 拍摄模式 tree */
    {"相位检测区域", 4, 0, 1}, /* 266 拍摄模式 tree */
    {"初切换识别目标设置", 4, 0, 1}, /* 267 拍摄模式 tree */
    {"人脸登记", 4, 0, 1}, /* 268 拍摄模式 tree */
    {"登记的人脸优先", 4, 0, 1}, /* 269 拍摄模式 tree */
    {"MF自动放大对焦", 4, 0, 1}, /* 270 拍摄模式 tree */
    {"对焦放大", 4, 0, 1}, /* 271 拍摄模式 tree */
    {"对焦放大时间", 4, 0, 1}, /* 272 拍摄模式 tree */
    {"@对0初始对焦放大倍率", 4, 0, 1}, /* 273 拍摄模式 tree */
    {"放大对焦中AF", 4, 0, 1}, /* 274 拍摄模式 tree */
    {"对焦辅助", 4, 0, 1}, /* 275 拍摄模式 tree */
    {"AIMF中自动放大对焦", 4, 0, 1}, /* 276 拍摄模式 tree */
    {"对焦放大时", 4, 0, 1}, /* 277 拍摄模式 tree */
    {"@40初始对焦放", 4, 0, 1}, /* 278 拍摄模式 tree */
    {"对焦放夫", 4, 0, 1}, /* 279 拍摄模式 tree */
    {"产40初始对焦放", 4, 0, 1}, /* 280 拍摄模式 tree */
    {"凵4凵3凵2凵1凵0凵1凵", 4, 0, 1}, /* 281 拍摄模式 tree */
    {"被摄体识别", 4, 0, 1}, /* 282 拍摄模式 tree */
    {"AI/MF", 4, 0, 1}, /* 283 拍摄模式 tree */
    {"向2焦区域识别目标", 4, 0, 1}, /* 284 拍摄模式 tree */
    {"初摄体识切换识别目标设置", 4, 0, 1}, /* 285 拍摄模式 tree */
    {"切换识别目标设置", 4, 0, 1}, /* 286 拍摄模式 tree */
    {"峰值显示", 4, 0, 1}, /* 287 拍摄模式 tree */
    {"峰值水平", 4, 0, 1}, /* 288 拍摄模式 tree */
    {"日期顺序", 4, 0, 1}, /* 289 拍摄模式 tree */
    {"放大倍率", 4, 0, 1}, /* 290 拍摄模式 tree */
    {"辶放大初始位置", 4, 0, 1}, /* 291 拍摄模式 tree */
    {"标准放大倍率", 4, 0, 1}, /* 292 拍摄模式 tree */
    {"对焦位置", 4, 0, 1}, /* 293 拍摄模式 tree */
    {"放大初始位置", 4, 0, 1}, /* 294 拍摄模式 tree */
    {"向2旋转", 4, 0, 1}, /* 295 拍摄模式 tree */
    {"间隔连续播放", 4, 0, 1}, /* 296 拍摄模式 tree */
    {"间隔播放速度", 4, 0, 1}, /* 297 拍摄模式 tree */
    {"以组显示", 4, 0, 1}, /* 298 拍摄模式 tree */
    {"回对焦边框显示", 4, 0, 1}, /* 299 拍摄模式 tree */
    {"驱动模式", 4, 1, 1}, /* 300 拍摄模式 md */
    {"自拍定时", 4, 1, 1}, /* 301 拍摄模式 md */
    {"自拍定时(连拍)", 4, 1, 1}, /* 302 拍摄模式 md */
    {"连续阶段曝光", 4, 0, 1}, /* 303 拍摄模式 md */
    {"自动放大", 4, 1, 1}, /* 304 拍摄模式 md */
    {"放大对焦时间", 4, 1, 1}, /* 305 拍摄模式 md */
    {"放大初始倍率", 4, 1, 1}, /* 306 拍摄模式 md */
    {"放大位置", 4, 1, 1}, /* 307 拍摄模式 md */
    {"对焦区域", 4, 1, 1}, /* 308 拍摄模式 md */
    {"对焦区域限制", 4, 1, 1}, /* 309 拍摄模式 md */
    {"换垂直和水平AF区", 4, 0, 1}, /* 310 拍摄模式 md */
    {"跟踪时的区域显示", 4, 1, 1}, /* 311 拍摄模式 md */
    {"AF-C区域显示", 4, 1, 1}, /* 312 拍摄模式 md */
    {"被摄体识别框显示", 4, 1, 1}, /* 313 拍摄模式 md */
    {"右眼/左眼选择", 4, 1, 1}, /* 314 拍摄模式 md */
    {"人体姿态识别", 4, 1, 1}, /* 315 拍摄模式 md */
    {"峰值色彩", 4, 1, 1}, /* 316 拍摄模式 md */
    {"AF-S优先级设置", 4, 1, 1}, /* 317 拍摄模式 md */
    {"AF-C优先级设置", 4, 1, 1}, /* 318 拍摄模式 md */
    {"对焦确认", 4, 1, 1}, /* 319 拍摄模式 md */
    {"AF时人脸/眼睛优先", 4, 1, 1}, /* 320 拍摄模式 md */
    {"预对焦", 4, 1, 1}, /* 321 拍摄模式 md */
    {"动物", 5, 0, 1}, /* 322 快门/静音 tree */
    {"白炽灯", 5, 0, 1}, /* 323 快门/静音 tree */
    {"触屏快门", 5, 0, 1}, /* 324 快门/静音 tree */
    {"团Proxy设置", 5, 0, 1}, /* 325 快门/静音 tree */
    {"我的菜", 5, 0, 1}, /* 326 快门/静音 tree */
    {"双吴式", 5, 0, 1}, /* 327 快门/静音 tree */
    {"静音模式", 5, 0, 1}, /* 328 快门/静音 tree */
    {"关机时快门", 5, 0, 1}, /* 329 快门/静音 tree */
    {"静音模式设置", 5, 0, 1}, /* 330 快门/静音 tree */
    {"快门类型", 5, 0, 1}, /* 331 快门/静音 tree */
    {"无镜头时释放快门", 5, 0, 1}, /* 332 快门/静音 tree */
    {"防闪烁设置", 5, 0, 1}, /* 333 快门/静音 tree */
    {"机械快门", 5, 0, 1}, /* 334 快门/静音 tree */
    {"间隔内的快门类型", 5, 0, 1}, /* 335 快门/静音 tree */
    {"向9扌〔网格线类型", 5, 0, 1}, /* 336 快门/静音 tree */
    {"帧速率低速限制", 5, 0, 1}, /* 337 快门/静音 tree */
    {"秒到900秒之间的", 5, 0, 1}, /* 338 快门/静音 tree */
    {"@无线闪光灯", 5, 0, 1}, /* 339 快门/静音 tree */
    {"禁止闪光", 5, 0, 1}, /* 340 快门/静音 tree */
    {"美肤效果", 5, 0, 1}, /* 341 快门/静音 tree */
    {"半按快门AF", 5, 0, 1}, /* 342 快门/静音 tree */
    {"中间固定", 5, 0, 1}, /* 343 快门/静音 tree */
    {"凵2凵1凵0凵1凵", 5, 0, 1}, /* 344 快门/静音 tree */
    {"捃播放筛选条件", 5, 0, 1}, /* 345 快门/静音 tree */
    {"辶照片捕获", 5, 0, 1}, /* 346 快门/静音 tree */
    {"显示旋转", 5, 0, 1}, /* 347 快门/静音 tree */
    {"无存储卡时释放快门", 5, 1, 1}, /* 348 快门/静音 md */
    {"快门声", 5, 1, 1}, /* 349 快门/静音 md */
    {"快门音量", 5, 1, 1}, /* 350 快门/静音 md */
    {"防闪烁", 5, 1, 1}, /* 351 快门/静音 md */
    {"快门类型优先", 5, 1, 1}, /* 352 快门/静音 md */
    {"长时曝光降噪", 5, 0, 1}, /* 353 快门/静音 tree */
    {"影像尺寸", 5, 0, 1}, /* 354 快门/静音 tree */
    {"精细", 5, 0, 1}, /* 355 快门/静音 tree */
    {"高巧0降噪", 5, 0, 1}, /* 356 快门/静音 tree */
    {"鸟类", 6, 0, 1}, /* 357 录音 tree */
    {"闪光灯", 6, 0, 1}, /* 358 录音 tree */
    {"已压缩", 6, 0, 1}, /* 359 录音 tree */
    {"@我的菜单", 6, 0, 1}, /* 360 录音 tree */
    {"双工", 6, 0, 1}, /* 361 录音 tree */
    {"枋实时取景显示", 6, 0, 1}, /* 362 录音 tree */
    {"设置效果开", 6, 0, 1}, /* 363 录音 tree */
    {"氵贝SO范围限制", 6, 0, 1}, /* 364 录音 tree */
    {"减轻红眼闪光", 6, 0, 1}, /* 365 录音 tree */
    {"自动闪光", 6, 0, 1}, /* 366 录音 tree */
    {"斑马线显示", 6, 0, 1}, /* 367 录音 tree */
    {"右眼/左眼选择", 6, 0, 1}, /* 368 录音 tree */
    {"值显亍0被摄体检测框显示", 6, 0, 1}, /* 369 录音 tree */
    {"选择/备忘录", 6, 0, 1}, /* 370 录音 tree */
    {"保持", 6, 0, 1}, /* 371 录音 tree */
    {"录音", 6, 1, 1}, /* 372 录音 md */
    {"录音音量", 6, 1, 1}, /* 373 录音 md */
    {"风声抑制", 6, 1, 1}, /* 374 录音 md */
    {"音频等级显示", 6, 1, 1}, /* 375 录音 md */
    {"耳机音量", 6, 1, 1}, /* 376 录音 md */
    {"操作音", 6, 1, 1}, /* 377 录音 md */
};

/* 各分类首页页码（1..54）；按表内连续分块计算 */
static void cat_page_start(const my_menu_state_t *s, int starts[MM_CAT_COUNT])
{
    int c, i, filled = 0;
    (void)s;
    for (c = 0; c < MM_CAT_COUNT; ++c) starts[c] = 1;
    for (i = 0; i < MM_CANDIDATE_COUNT; i += MM_ROWS_PER_PAGE) {
        int cat = g_mm_candidates[i].cat;
        if (filled < MM_CAT_COUNT && (i == 0 || g_mm_candidates[i - 1].cat != cat)) {
            starts[cat] = i / MM_ROWS_PER_PAGE + 1;
            ++filled;
        }
    }
}

static int page_first_cat(int page)
{
    int idx = (page - 1) * MM_ROWS_PER_PAGE;
    if (idx < 0) idx = 0;
    if (idx >= MM_CANDIDATE_COUNT) idx = MM_CANDIDATE_COUNT - 1;
    return g_mm_candidates[idx].cat;
}

/* ============ 渲染 ============ */
static void render_topbar_picker(const my_menu_state_t *s, const char *title, int pnum, int pden)
{
    char pn[24];
    (void)s;
    pn[0] = 0;
    fill_rect(0, 0, MM_FB_W, MM_PICK_TOP, C_TOPBAR);
    draw_text(FONT_LG, title, 2, -4, C_TEXT);
    mm_append_u(pn, (unsigned)pnum);
    mm_append(pn, "/");
    mm_append_u(pn, (unsigned)pden);
    draw_text_right(FONT_LG, pn, 638, -2, C_TEXT);
}

static void render_bottom_picker(const my_menu_state_t *s)
{
    int cy = 456;
    (void)s;
    fill_rect(0, MM_BOT_Y, MM_FB_W, MM_FB_H - MM_BOT_Y, C_BLACK);
    /* 页面（拨盘图标+文本），217 实测组 x347..430 */
    icon_fan(357, cy, C_TEXT);
    draw_text(FONT_MD, "页面", 372, cy - FONT_MD->line_h / 2, C_TEXT);
    /* 🗑? 组 x479..528 */
    icon_bin(483, cy, C_TEXT);
    draw_text(FONT_MD, "?", 504, cy - FONT_MD->line_h / 2, C_TEXT);
    /* MENU 返回组（自绘偏宽：x562..638，参照实测 565..628） */
    icon_menu_box(562, cy, C_TEXT);
    icon_return(632, cy, C_TEXT);
}

static void render_bottom_position(void)
{
    int cy = 456;
    fill_rect(0, MM_BOT_Y, MM_FB_W, MM_FB_H - MM_BOT_Y, C_BLACK);
    icon_fan(446, cy, C_TEXT);
    draw_text(FONT_MD, "页面", 461, cy - FONT_MD->line_h / 2, C_TEXT);
    icon_menu_box(562, cy, C_TEXT);
    icon_return(632, cy, C_TEXT);
}

static void render_bottom_list(void)
{
    int cy = 456;
    fill_rect(0, MM_BOT_Y, MM_FB_W, MM_FB_H - MM_BOT_Y, C_BLACK);
    icon_fan(300, cy, C_TEXT);
    draw_text(FONT_MD, "页面", 315, cy - FONT_MD->line_h / 2, C_TEXT);
    icon_bin(426, cy, C_TEXT);
    draw_text(FONT_MD, "?", 447, cy - FONT_MD->line_h / 2, C_TEXT);
    icon_menu_box(527, cy, C_TEXT);
    draw_text(FONT_MD, "关闭", 592, cy - FONT_MD->line_h / 2, C_TEXT);
}

/* 217：双栏选择器 */
static void render_picker(const my_menu_state_t *s)
{
    int k, i;
    char buf[64];
    fill_rect(0, 0, MM_FB_W, MM_FB_H, C_PANEL_R);
    fill_rect(0, MM_PICK_TOP, MM_SPLIT_X, MM_PANEL_BOT - MM_PICK_TOP, C_PANEL_L);
    /* 标题用半角 ':' —— 字形库（glyph_data.h 390 字形）无全角 '：' U+FF1A，
     * 转录名「添加项目：选择项目」，渲染取半角近似（差异记 docs/走查表-R4.md） */
    render_topbar_picker(s, "添加项目:选择项目", s->page, MM_PAGE_COUNT);

    /* 左栏 7 分类：图标块 + 编号徽记 + 分类名 */
    for (k = 0; k < MM_CAT_COUNT; ++k) {
        int top = MM_PICK_TOP + k * MM_ROW_PITCH;
        int cy = top + MM_ROW_PITCH / 2;
        unsigned tile = g_tile_color[k];
        int act = (k == s->cat);
        fill_rect(MM_TILE_X, top, MM_TILE_W, MM_ROW_PITCH, tile);
        tile_icon(k, MM_TILE_X + MM_TILE_W / 2, cy, C_TEXT);
        draw_badge(MM_BADGE_X, top + MM_BADGE_YOFF, 26, 26,
                   act ? C_BADGE_ON : C_BADGE_OFF, act ? C_TEXT : 0x884444, k + 1, 3);
        draw_text(FONT_LG, g_mm_cat_names[k], MM_CAT_NAME_X, top + 1,
                  act ? C_TEXT_HI : C_TEXT_DIM);
    }

    /* 右栏条目：7 行/页 */
    for (i = 0; i < MM_ROWS_PER_PAGE; ++i) {
        int idx = (s->page - 1) * MM_ROWS_PER_PAGE + i;
        int top = MM_PICK_TOP + i * MM_ROW_PITCH;
        const mm_candidate_t *cand;
        unsigned txt;
        if (idx >= MM_CANDIDATE_COUNT) break;
        cand = &g_mm_candidates[idx];
        if (i == s->row) {
            fill_rect(MM_SELBAR_X, top + MM_SELBAR_YOFF, MM_SELBAR_W, MM_SELBAR_H, C_SEL);
            frame_rect(MM_SELBAR_X, top + MM_SELBAR_YOFF, MM_SELBAR_W, MM_SELBAR_H, C_SEL_EDGE);
            txt = C_TEXT;
        } else {
            txt = C_TEXT;
        }
        if (cand->icon) {
            row_icon(MM_ROW_ICON_X, top + MM_ROW_PITCH / 2, cand->icon, txt);
            trunc_name(cand->name, FONT_MD, 220, buf, sizeof buf);
            draw_text(FONT_MD, buf, MM_ROW_NAME_X_IC, top + 5, txt);
        } else {
            trunc_name(cand->name, FONT_MD, 240, buf, sizeof buf);
            draw_text(FONT_MD, buf, MM_ROW_NAME_X, top + 5, txt);
        }
    }

    /* 双 ▼（217 实测：左 #DDDDDD x223..240 / 右 x496..513，墨迹 y421..430） */
    draw_chevron(MM_CHEV_L_X, MM_CHEV_Y, 1, C_TEXT);
    draw_chevron(MM_CHEV_R_X, MM_CHEV_Y, 1, C_TEXT_HI);
    render_bottom_picker(s);
}

/* 277：选择位置 */
static void render_position(const my_menu_state_t *s)
{
    int k;
    char buf[64];
    fill_rect(0, 0, MM_FB_W, MM_FB_H, C_PANEL_R);
    fill_rect(0, MM_PICK_TOP, MM_SPLIT_X, MM_PANEL_BOT - MM_PICK_TOP, C_PANEL_L);
    render_topbar_picker(s, "添加项目:选择位置", s->pos_sel, MM_SLOT_COUNT);

    for (k = 0; k < MM_SLOT_COUNT; ++k) {
        int top = MM_PICK_TOP + k * MM_ROW_PITCH;
        int sel = (k + 1 == s->pos_sel);
        const char *nm;
        if (s->items[s->tab][k].used) {
            nm = s->items[s->tab][k].name;
        } else {
            /* 我的菜单1..6 占位名（277 设计转录） */
            buf[0] = 0;
            mm_append(buf, "我的菜单");
            mm_append_u(buf, (unsigned)(k + 1));
            nm = buf;
        }
        draw_badge(MM_BADGE_X, top + MM_BADGE_YOFF, 26, 26,
                   sel ? C_TEXT_DIM : C_PANEL_R, sel ? C_TEXT : 0x444444, k + 1, 3);
        {
            char tmp[64];
            trunc_name(nm, FONT_LG, 250, tmp, sizeof tmp);
            draw_text(FONT_LG, tmp, MM_CAT_NAME_X, top + 1, sel ? C_TEXT_HI : C_TEXT_DIM);
        }
    }

    /* 右面板：橙顶线 + 提示（277 实测 y46..47 线，文字墨迹 y58..87） */
    fill_rect(372, 46, 268, 2, C_LINE_TOP);
    draw_text(FONT_LG, "添加到该位置。", 380, 51, C_TEXT);
    render_bottom_position();
}

/* 17 语境：我的菜单列表（双页签） */
static void render_list(const my_menu_state_t *s)
{
    int k, row;
    char buf[64];
    /* 顶栏（黑）+ 面包屑 + 页码（tab+1/2，设计裁定） */
    fill_rect(0, 0, MM_FB_W, MM_FB_H, C_PANEL_R);
    fill_rect(0, 0, MM_FB_W, MM_L_TOP_H, C_BLACK);
    {
        char crumb[64];
        crumb[0] = 0;
        mm_append(crumb, "我的菜单 > ");
        mm_append(crumb, s->tab ? "我的菜单 2" : "我的菜单");
        draw_text(FONT_LG, crumb, 2, -4, C_TEXT);
        draw_text_right(FONT_LG, s->tab ? "2/2" : "1/2", 638, -2, C_TEXT);
    }

    /* 侧栏 8 块 48x48（17 实测：y=43+48k，t1 灰选中） */
    for (k = 0; k < 8; ++k) {
        int top = MM_L_TOP_H + k * MM_L_SIDE_TILE;
        static const unsigned side_col[8] = {
            0x777777, 0x555555, 0x441111, 0x441133, 0x331144, 0x002244, 0x113311, 0x332200
        };
        fill_rect(0, top, MM_L_SIDE_TILE, MM_L_SIDE_TILE, side_col[k]);
        switch (k) {
        case 0: draw_text(FONT_LG, "★", 11, top + 6, C_TEXT); break;
        case 1: tile_icon(4, 24, top + 24, C_TEXT_DIM); break;
        case 2: tile_icon(0, 24, top + 24, C_TEXT); break;
        case 3: tile_icon(1, 24, top + 24, C_TEXT_DIM); break;
        case 4: tile_icon(2, 24, top + 24, C_TEXT_DIM); break;
        case 5: draw_right_tri(18, top + 24, 6, C_TEXT_DIM); break;
        case 6: tile_icon(3, 24, top + 24, C_TEXT_DIM); break;
        default: tile_icon(4, 24, top + 24, C_TEXT_DIM); break;
        }
        if (k == 0) frame_rect(1, top + 1, MM_L_SIDE_TILE - 2, MM_L_SIDE_TILE - 2, C_TEXT);
    }

    /* 子页签列（双页签）：1 我的菜单 / 2 我的菜单 2（名在 134 硬裁剪，17 语境） */
    fill_rect(MM_L_SUBTAB_X, MM_L_TOP_H, MM_L_SUBTAB_W, MM_PANEL_BOT - MM_L_TOP_H, C_PANEL_L);
    fill_rect(MM_L_SEP_X, MM_L_TOP_H, 2, MM_PANEL_BOT - MM_L_TOP_H, C_SUBSEP);
    for (k = 0; k < MM_TAB_COUNT; ++k) {
        int top = MM_L_TOP_H + k * MM_ROW_PITCH;
        int act = (k == s->tab);
        draw_badge(MM_BADGE_X, top + 12, 26, 26,
                   act ? C_TEXT_DIM : 0x333333, act ? C_TEXT : 0x777777, k + 1, 3);
        g_clip_x = MM_L_SEP_X;
        draw_text(FONT_SM, k ? "我的菜单 2" : "我的菜单", 103, top + 6,
                  act ? C_TEXT : C_TEXT_DIM);
        g_clip_x = MM_FB_W;
    }

    /* 列表区：行 0..2 动作行 + 行 3..6 槽位（每页签 4 可见，第 2 屏经 页面 按钮翻出） */
    for (row = 0; row < 7; ++row) {
        int top = MM_L_TOP_H + row * MM_ROW_PITCH;
        int sel = (row == s->list_sel);
        const char *nm = 0;
        unsigned col = C_TEXT_DIM;
        int arrow_orange = 0;
        if (row == 0)      { nm = "添加项目"; col = C_TEXT; arrow_orange = 1; }
        else if (row == 1) { nm = "选择位置"; col = C_TEXT_DIM; }
        else if (row == 2) { nm = "从我的菜单显示"; col = C_TEXT_DIM; }
        else {
            int slot = s->list_page * 4 + (row - 3);
            if (slot < MM_SLOT_COUNT && s->items[s->tab][slot].used) {
                nm = s->items[s->tab][slot].name;
                col = C_TEXT_DIM;
            } else if (slot < MM_SLOT_COUNT) {
                buf[0] = 0;
                mm_append(buf, "我的菜单");
                mm_append_u(buf, (unsigned)(slot + 1));
                nm = buf;
            }
        }
        if (sel) {
            fill_rect(MM_L_SELBAR_X, top, MM_L_SELBAR_W, MM_ROW_PITCH, C_SEL);
            frame_rect(MM_L_SELBAR_X, top, MM_L_SELBAR_W, MM_ROW_PITCH, C_SEL_EDGE);
            col = C_TEXT;
            arrow_orange = 0;
        }
        if (nm) {
            char tmp[64];
            trunc_name(nm, FONT_LG, 430, tmp, sizeof tmp);
            draw_text(FONT_LG, tmp, 144, top, col);
        }
        if (row < 3)
            draw_right_tri(611, top + MM_ROW_PITCH / 2, 5,
                           arrow_orange ? C_ORANGE : (sel ? C_TEXT : C_TEXT_DIM));
        if (row == 2) {
            draw_text_right(FONT_LG, s->show_from_my_menu ? "开" : "关", 632, top,
                            sel ? C_TEXT : C_TEXT);
        }
        if (row < 6) fill_rect(MM_L_LIST_X, top + MM_ROW_PITCH - 1, MM_FB_W - MM_L_LIST_X, 1, C_SEPLINE);
    }
    render_bottom_list();
}

/* 18：从我的菜单显示 开关弹窗 */
static void render_settings(const my_menu_state_t *s)
{
    int k;
    /* 背景 = 我的菜单页 + 压暗（18 语境） */
    render_list(s);
    {
        int i, j;
        for (j = 0; j < MM_FB_H; ++j)
            for (i = 0; i < MM_FB_W; ++i) {
                unsigned char *p = &g_fb[(j * MM_FB_W + i) * 3];
                p[0] = (unsigned char)(p[0] / 4);
                p[1] = (unsigned char)(p[1] / 4);
                p[2] = (unsigned char)(p[2] / 4);
            }
    }
    /* 弹窗框 */
    fill_rect(MM_DLG_X, MM_DLG_Y, MM_DLG_W, MM_DLG_H, C_DLG_BG);
    fill_rect(MM_DLG_X + 1, MM_DLG_Y + 1, MM_DLG_W - 2, MM_DLG_TITLE_H, C_BLACK);
    fill_rect(MM_DLG_X + 1, MM_DLG_BODY_BOT + 1, MM_DLG_W - 2, 469 - MM_DLG_BODY_BOT, C_BLACK);
    frame_rect(MM_DLG_X, MM_DLG_Y, MM_DLG_W, MM_DLG_H, C_DLG_EDGE);
    /* 标题（参照 18 为 ~36px 大字，我方字形库上限 26px/LG——差异见走查表） */
    draw_text(FONT_LG, "从我的菜单显示", 77, 20, C_TEXT);

    /* 选项行：开/关（选中值=亮环+橙条；未选=实心盘；行距 51px 实测口径） */
    for (k = 0; k < 2; ++k) {
        int top = MM_DLG_ROW0_Y + k * MM_DLG_ROW_PITCH;
        int val = (k == 0) ? 1 : 0;             /* 行 0=开(1) 行 1=关(0) */
        int is_val = (s->show_from_my_menu == val);
        unsigned hole;
        if (is_val) {
            fill_rect(MM_DLG_ROW_X, top, MM_DLG_ROW_W, MM_DLG_ROW_H, C_SEL);
            frame_rect(MM_DLG_ROW_X, top, MM_DLG_ROW_W, MM_DLG_ROW_H, C_SEL_EDGE);
        }
        hole = is_val ? C_SEL : C_DLG_BG;
        if (is_val)
            draw_radio_ring(MM_DLG_RADIO_X + 11, top + MM_DLG_RADIO_CY, C_RADIO, hole);
        else
            draw_radio_disc(MM_DLG_RADIO_X + 11, top + MM_DLG_RADIO_CY, C_RADIO);
        draw_text(FONT_LG, val ? "开" : "关", MM_DLG_OPT_X, top, C_TEXT);
    }

    /* 按钮：🗑? / MENU 返回（18 实测 x399..471 / x488..566，y410..463） */
    frame_rect(MM_DLG_BTN1_X, MM_DLG_BTN_Y, MM_DLG_BTN1_W, 54, C_BTN_EDGE);
    icon_bin(411, 438, C_TEXT);
    draw_text(FONT_MD, "?", 449, 438 - FONT_MD->line_h / 2, C_TEXT);
    frame_rect(MM_DLG_BTN2_X, MM_DLG_BTN_Y, MM_DLG_BTN2_W, 54, C_BTN_EDGE);
    icon_menu_box(494, 438, C_TEXT);
    icon_return(546, 438, C_TEXT);
}

void my_menu_render(const my_menu_state_t *s, unsigned char *rgb)
{
    g_clip_x = MM_FB_W;
    switch (s->mode) {
    case MM_MODE_ADD_PICKER: render_picker(s); break;
    case MM_MODE_POSITION:   render_position(s); break;
    case MM_MODE_SETTINGS:   render_settings(s); break;
    default:                 render_list(s); break;
    }
    mm_copy(rgb, g_fb, MM_FB_W * MM_FB_H * 3);
}

/* ============ 状态机 ============ */
static void set_mode(my_menu_state_t *s, mm_mode_t m)
{
    if (s->mode != m) {
        s->mode = m;
        s->ev_mode_change++;
    }
}

void my_menu_init(my_menu_state_t *s)
{
    int t, k;
    s->tab = 0;
    s->mode = MM_MODE_LIST;
    s->page = 1;
    s->cat = 0;
    s->row = 0;
    s->list_sel = 0;
    s->list_page = 0;
    s->pos_sel = 1;
    s->pending = -1;
    for (t = 0; t < MM_TAB_COUNT; ++t) {
        s->item_count[t] = 0;
        for (k = 0; k < MM_SLOT_COUNT; ++k) {
            s->items[t][k].name = 0;
            s->items[t][k].icon = 0;
            s->items[t][k].used = 0;
        }
    }
    s->show_from_my_menu = 1;
    s->settings_focus = 0;
    s->ev_total = s->ev_add = s->ev_move = s->ev_toggle = s->ev_page_turn = 0;
    s->ev_cat_switch = s->ev_row_select = s->ev_tab_switch = 0;
    s->ev_mode_change = s->ev_del = s->ev_settings = 0;
    mm_event(s, "init: LIST tab0");
}

void my_menu_open_picker(my_menu_state_t *s)
{
    set_mode(s, MM_MODE_ADD_PICKER);
    s->page = 1;
    s->cat = 0;
    s->row = 0;
    mm_event(s, "mode: ->ADD_PICKER page 1/54");
}

void my_menu_open_settings(my_menu_state_t *s)
{
    s->settings_focus = s->show_from_my_menu ? 0 : 1;
    set_mode(s, MM_MODE_SETTINGS);
    s->ev_settings++;
    mm_event(s, "mode: ->SETTINGS 从我的菜单显示");
}

void my_menu_back(my_menu_state_t *s)
{
    if (s->mode == MM_MODE_LIST) {
        mm_event(s, "back: LIST(ignored)");
        return;
    }
    {
        char txt[MM_EV_STR];
        txt[0] = 0;
        mm_append(txt, "back: ->LIST from mode ");
        mm_append_u(txt, (unsigned)s->mode);
        set_mode(s, MM_MODE_LIST);
        s->pending = -1;
        mm_event(s, txt);
    }
}

void my_menu_page_next(my_menu_state_t *s)
{
    if (s->mode == MM_MODE_ADD_PICKER) {
        if (s->page < MM_PAGE_COUNT) {
            char txt[MM_EV_STR];
            txt[0] = 0;
            mm_append(txt, "page: ");
            mm_append_u(txt, (unsigned)s->page);
            s->page++;
            s->cat = page_first_cat(s->page);   /* 页码跨分类时左栏联动 */
            s->row = 0;
            s->ev_page_turn++;
            mm_append(txt, "->");
            mm_append_u(txt, (unsigned)s->page);
            mm_append(txt, " (");
            mm_append_u(txt, (unsigned)s->page);
            mm_append(txt, "/54)");
            mm_event(s, txt);
        } else {
            mm_event(s, "page: at 54/54 (clamp)");
        }
    } else if (s->mode == MM_MODE_LIST) {
        if (s->list_page * 4 + 4 < MM_SLOT_COUNT) {
            s->list_page++;
            s->list_sel = 3;
            s->ev_page_turn++;
            mm_event(s, "page: LIST slots ->5..6");
        } else {
            mm_event(s, "page: LIST at end");
        }
    } else {
        mm_event(s, "page: ignored");
    }
}

void my_menu_page_prev(my_menu_state_t *s)
{
    if (s->mode == MM_MODE_ADD_PICKER) {
        if (s->page > 1) {
            char txt[MM_EV_STR];
            txt[0] = 0;
            mm_append(txt, "page: ");
            mm_append_u(txt, (unsigned)s->page);
            s->page--;
            s->cat = page_first_cat(s->page);
            s->row = 0;
            s->ev_page_turn++;
            mm_append(txt, "->");
            mm_append_u(txt, (unsigned)s->page);
            mm_event(s, txt);
        } else {
            mm_event(s, "page: at 1/54 (clamp)");
        }
    } else if (s->mode == MM_MODE_LIST) {
        if (s->list_page > 0) {
            s->list_page--;
            s->list_sel = 3;
            s->ev_page_turn++;
            mm_event(s, "page: LIST slots ->1..4");
        } else {
            mm_event(s, "page: LIST at start");
        }
    } else {
        mm_event(s, "page: ignored");
    }
}

void my_menu_add(my_menu_state_t *s)
{
    int idx, tab, slot;
    char txt[MM_EV_STR];
    if (s->mode != MM_MODE_ADD_PICKER) {
        mm_event(s, "add: not in ADD_PICKER (ignored)");
        return;
    }
    idx = (s->page - 1) * MM_ROWS_PER_PAGE + s->row;
    if (idx < 0 || idx >= MM_CANDIDATE_COUNT) {
        mm_event(s, "add: bad index");
        return;
    }
    tab = s->tab;
    if (s->item_count[tab] >= MM_SLOT_COUNT) {
        mm_event(s, "add: tab full (6/6)");
        return;
    }
    slot = s->item_count[tab];
    s->items[tab][slot].name = g_mm_candidates[idx].name;
    s->items[tab][slot].icon = g_mm_candidates[idx].icon;
    s->items[tab][slot].used = 1;
    s->item_count[tab]++;
    s->pending = slot;
    s->pos_sel = slot + 1;
    s->ev_add++;
    set_mode(s, MM_MODE_POSITION);
    txt[0] = 0;
    mm_append(txt, "add: ");
    mm_append(txt, g_mm_candidates[idx].name);
    mm_append(txt, " -> tab");
    mm_append_u(txt, (unsigned)tab);
    mm_append(txt, " pos");
    mm_append_u(txt, (unsigned)s->pos_sel);
    mm_append(txt, " (选择位置)");
    mm_event(s, txt);
}

void my_menu_move(my_menu_state_t *s, int pos)
{
    int tab = s->tab, from, to, k;
    mm_slot_t tmp;
    char txt[MM_EV_STR];
    if (pos < 1) pos = 1;
    if (pos > MM_SLOT_COUNT) pos = MM_SLOT_COUNT;
    from = s->pending;
    if (from < 0) {
        from = s->list_sel >= 3 ? s->list_page * 4 + (s->list_sel - 3) : -1;
    }
    if (from < 0 || from >= s->item_count[tab]) {
        txt[0] = 0;
        mm_append(txt, "move: no pending item (pos ");
        mm_append_u(txt, (unsigned)pos);
        mm_append(txt, ")");
        mm_event(s, txt);
        return;
    }
    to = pos - 1;
    if (to >= s->item_count[tab]) to = s->item_count[tab] - 1;
    tmp = s->items[tab][from];
    if (to < from) {
        for (k = from; k > to; --k) s->items[tab][k] = s->items[tab][k - 1];
    } else {
        for (k = from; k < to; ++k) s->items[tab][k] = s->items[tab][k + 1];
    }
    s->items[tab][to] = tmp;
    s->pending = -1;
    s->pos_sel = to + 1;
    s->list_sel = (to < 4 && s->list_page == 0) ? to + 3 : s->list_sel;
    s->ev_move++;
    set_mode(s, MM_MODE_LIST);
    txt[0] = 0;
    mm_append(txt, "move: ");
    mm_append(txt, tmp.name ? tmp.name : "?");
    mm_append(txt, " -> pos");
    mm_append_u(txt, (unsigned)(to + 1));
    mm_event(s, txt);
}

void my_menu_toggle(my_menu_state_t *s)
{
    char txt[MM_EV_STR];
    s->show_from_my_menu ^= 1;
    s->settings_focus = s->show_from_my_menu ? 0 : 1;
    s->ev_toggle++;
    txt[0] = 0;
    mm_append(txt, "toggle: 从我的菜单显示 ");
    mm_append_u(txt, (unsigned)(s->show_from_my_menu ^ 1));
    mm_append(txt, "->");
    mm_append_u(txt, (unsigned)s->show_from_my_menu);
    mm_event(s, txt);
}

void my_menu_del(my_menu_state_t *s)
{
    int tab = s->tab, slot, k;
    char txt[MM_EV_STR];
    if (s->list_sel < 3) {
        mm_event(s, "del: no item selected");
        return;
    }
    slot = s->list_page * 4 + (s->list_sel - 3);
    if (slot >= s->item_count[tab] || !s->items[tab][slot].used) {
        mm_event(s, "del: slot empty");
        return;
    }
    txt[0] = 0;
    mm_append(txt, "del: ");
    mm_append(txt, s->items[tab][slot].name);
    for (k = slot; k + 1 < s->item_count[tab]; ++k)
        s->items[tab][k] = s->items[tab][k + 1];
    s->item_count[tab]--;
    s->items[tab][s->item_count[tab]].name = 0;
    s->items[tab][s->item_count[tab]].used = 0;
    s->ev_del++;
    mm_event(s, txt);
}

void my_menu_set_tab(my_menu_state_t *s, int tab)
{
    char txt[MM_EV_STR];
    if (tab < 0) tab = 0;
    if (tab > 1) tab = 1;
    if (tab == s->tab) {
        mm_event(s, "tab: unchanged");
        return;
    }
    txt[0] = 0;
    mm_append(txt, "tab: ");
    mm_append_u(txt, (unsigned)s->tab);
    s->tab = tab;
    s->list_sel = 0;
    s->list_page = 0;
    s->ev_tab_switch++;
    mm_append(txt, "->");
    mm_append_u(txt, (unsigned)tab);
    mm_append(txt, tab ? " (我的菜单 2)" : " (我的菜单)");
    mm_event(s, txt);
}

/* ============ 命中测试与点击 ============ */
mm_hit_t my_menu_hit_test(const my_menu_state_t *s, int x, int y)
{
    mm_hit_t h;
    h.zone = MM_ZONE_NONE;
    h.index = -1;
    switch (s->mode) {
    case MM_MODE_ADD_PICKER:
        if (y < MM_PICK_TOP) { h.zone = MM_ZONE_TOPBAR; return h; }
        if (y >= 414 && y < 427) {
            if (x >= 200 && x <= 262) { h.zone = MM_ZONE_CHEV_L; return h; }
            if (x >= 477 && x <= 531) { h.zone = MM_ZONE_CHEV_R; return h; }
        }
        if (y >= MM_BOT_Y) {
            if (x >= 340 && x <= 435) h.zone = MM_ZONE_BOTTOM_PAGE;
            else if (x >= 475 && x <= 532) h.zone = MM_ZONE_BOTTOM_HELP;
            else if (x >= 556 && x <= 639) h.zone = MM_ZONE_BOTTOM_CLOSE;
            return h;
        }
        if (y >= MM_PICK_TOP && y < MM_PANEL_BOT) {
            int k = (y - MM_PICK_TOP) / MM_ROW_PITCH;
            if (k >= 0 && k < MM_ROWS_PER_PAGE) {
                if (x < MM_SPLIT_X) { h.zone = MM_ZONE_CAT; h.index = k; }
                else { h.zone = MM_ZONE_ROW; h.index = k; }
            }
        }
        return h;
    case MM_MODE_POSITION:
        if (y < MM_PICK_TOP) { h.zone = MM_ZONE_TOPBAR; return h; }
        if (y >= MM_BOT_Y) {
            if (x >= 432 && x <= 523) h.zone = MM_ZONE_BOTTOM_PAGE;
            else if (x >= 556 && x <= 639) h.zone = MM_ZONE_BOTTOM_CLOSE;
            return h;
        }
        if (y >= MM_PICK_TOP && y < MM_PANEL_BOT && x < MM_SPLIT_X) {
            int k = (y - MM_PICK_TOP) / MM_ROW_PITCH;
            if (k >= 0 && k < MM_SLOT_COUNT) { h.zone = MM_ZONE_POS; h.index = k + 1; }
        }
        return h;
    case MM_MODE_SETTINGS: {
        int k;
        for (k = 0; k < 2; ++k) {
            int top = MM_DLG_ROW0_Y + k * MM_DLG_ROW_PITCH;
            if (y >= top && y < top + MM_DLG_ROW_H && x >= MM_DLG_ROW_X && x <= MM_DLG_ROW_X + MM_DLG_ROW_W) {
                h.zone = MM_ZONE_OPT; h.index = k;
                return h;
            }
        }
        if (y >= MM_DLG_BTN_Y && y < MM_DLG_BTN_Y + 54) {
            if (x >= MM_DLG_BTN1_X && x <= MM_DLG_BTN1_X + MM_DLG_BTN1_W) {
                h.zone = MM_ZONE_DLG_BTN; h.index = 0;
            } else if (x >= MM_DLG_BTN2_X && x <= MM_DLG_BTN2_X + MM_DLG_BTN2_W) {
                h.zone = MM_ZONE_DLG_BTN; h.index = 1;
            }
        }
        return h;
    }
    default: /* LIST */
        if (y < MM_L_TOP_H) { h.zone = MM_ZONE_TOPBAR; return h; }
        if (y >= MM_BOT_Y) {
            if (x >= 286 && x <= 378) h.zone = MM_ZONE_BOTTOM_PAGE;
            else if (x >= 418 && x <= 476) h.zone = MM_ZONE_BOTTOM_HELP;
            else if (x >= 522 && x <= 639) h.zone = MM_ZONE_BOTTOM_CLOSE;
            return h;
        }
        if (y >= MM_L_TOP_H && y < MM_PANEL_BOT) {
            int k = (y - MM_L_TOP_H) / MM_ROW_PITCH;
            if (k >= 0 && k < 7) {
                if (x >= MM_L_SUBTAB_X && x < MM_L_SEP_X) {
                    if (k < MM_TAB_COUNT) { h.zone = MM_ZONE_TAB; h.index = k; }
                } else if (x >= MM_L_LIST_X) {
                    h.zone = MM_ZONE_LIST_ROW; h.index = k;
                }
            }
        }
        return h;
    }
}

void my_menu_tap(my_menu_state_t *s, int x, int y)
{
    mm_hit_t h = my_menu_hit_test(s, x, y);
    char txt[MM_EV_STR];
    txt[0] = 0;
    switch (h.zone) {
    case MM_ZONE_CAT: {
        int starts[MM_CAT_COUNT];
        cat_page_start(s, starts);
        s->cat = h.index;
        s->page = starts[h.index];      /* 分类切换重置右栏（回该分类首页，行 0） */
        s->row = 0;
        s->ev_cat_switch++;
        mm_append(txt, "tap: cat ");
        mm_append_u(txt, (unsigned)(h.index + 1));
        mm_append(txt, " ");
        mm_append(txt, g_mm_cat_names[h.index]);
        mm_append(txt, " -> page ");
        mm_append_u(txt, (unsigned)s->page);
        mm_event(s, txt);
        break;
    }
    case MM_ZONE_ROW:
        if (h.index == s->row) {
            my_menu_add(s);             /* 单击即入：再次点击选中行 = 提取并转选择位置 */
        } else {
            s->row = h.index;
            s->ev_row_select++;
            mm_append(txt, "tap: row ");
            mm_append_u(txt, (unsigned)(h.index + 1));
            mm_append(txt, " select");
            mm_event(s, txt);
        }
        break;
    case MM_ZONE_POS:
        my_menu_move(s, h.index);
        break;
    case MM_ZONE_TAB:
        my_menu_set_tab(s, h.index);
        break;
    case MM_ZONE_LIST_ROW:
        if (h.index == 0) {
            my_menu_open_picker(s);
        } else if (h.index == 1) {
            /* 选择位置（排序当前选中项；无选中则首项） */
            int tab = s->tab;
            if (s->list_sel >= 3 && s->list_page * 4 + (s->list_sel - 3) < s->item_count[tab])
                s->pending = s->list_page * 4 + (s->list_sel - 3);
            else if (s->item_count[tab] > 0)
                s->pending = 0;
            else {
                mm_event(s, "tap: 选择位置 no item");
                break;
            }
            s->pos_sel = s->pending + 1;
            set_mode(s, MM_MODE_POSITION);
            mm_event(s, "tap: 选择位置 ->POSITION (排序)");
        } else if (h.index == 2) {
            my_menu_open_settings(s);
        } else {
            int slot = s->list_page * 4 + (h.index - 3);
            if (slot < MM_SLOT_COUNT) {
                if (s->list_sel == h.index && s->items[s->tab][slot].used) {
                    s->pending = slot;
                    s->pos_sel = slot + 1;
                    set_mode(s, MM_MODE_POSITION);
                    mm_append(txt, "tap: item ");
                    mm_append(txt, s->items[s->tab][slot].name);
                    mm_append(txt, " ->POSITION (排序)");
                    mm_event(s, txt);
                } else {
                    s->list_sel = h.index;
                    s->ev_row_select++;
                    mm_append(txt, "tap: list row ");
                    mm_append_u(txt, (unsigned)(h.index + 1));
                    mm_append(txt, " select");
                    mm_event(s, txt);
                }
            }
        }
        break;
    case MM_ZONE_OPT: {
        int want = (h.index == 0) ? 1 : 0;
        if (s->show_from_my_menu != want) {
            my_menu_toggle(s);
        } else {
            s->settings_focus = h.index;
            mm_event(s, "tap: opt (same value)");
        }
        break;
    }
    case MM_ZONE_DLG_BTN:
        if (h.index == 0) {
            my_menu_del(s);             /* 🗑? 按钮 = 删除选中项（回 LIST 语境） */
        } else {
            my_menu_back(s);
        }
        break;
    case MM_ZONE_BOTTOM_PAGE:
        if (s->mode == MM_MODE_ADD_PICKER) {
            my_menu_page_next(s);
        } else if (s->mode == MM_MODE_LIST) {
            my_menu_set_tab(s, s->tab ? 0 : 1);   /* 「页面」= 双页签翻页 */
        } else if (s->mode == MM_MODE_POSITION) {
            my_menu_move(s, s->pos_sel);
        } else {
            mm_event(s, "tap: bottom page (ignored)");
        }
        break;
    case MM_ZONE_BOTTOM_HELP:
        my_menu_del(s);
        break;
    case MM_ZONE_BOTTOM_CLOSE:
        my_menu_back(s);
        break;
    case MM_ZONE_CHEV_L:
        my_menu_page_prev(s);
        break;
    case MM_ZONE_CHEV_R:
        my_menu_page_next(s);
        break;
    default:
        mm_append(txt, "tap: (");
        mm_append_u(txt, (unsigned)x);
        mm_append(txt, ",");
        mm_append_u(txt, (unsigned)y);
        mm_append(txt, ") no zone");
        mm_event(s, txt);
        break;
    }
}

/* ============ 性能（now_ms 入参差值记账；调用方采样 t_begin/t_end） ============ */
OV_DATA static my_menu_perf_t g_perf;

void my_menu_perf_record(unsigned t_begin_ms, unsigned t_end_ms)
{
    unsigned dt = t_end_ms - t_begin_ms;
    g_perf.calls++;
    g_perf.last_ms = dt;
    if (g_perf.calls == 1 || dt < g_perf.min_ms) g_perf.min_ms = dt;
    if (dt > g_perf.max_ms) g_perf.max_ms = dt;
    g_perf.total_ms += dt;
}

const my_menu_perf_t *my_menu_perf(void) { return &g_perf; }

void my_menu_perf_reset(void)
{
    g_perf.calls = 0;
    g_perf.last_ms = g_perf.min_ms = g_perf.max_ms = 0;
    g_perf.total_ms = 0;
}

/* ============ 统计（模块自记账） ============ */
void my_menu_stats(const my_menu_state_t *s, my_menu_stats_t *out)
{
    unsigned i, str_bytes = 0;
    for (i = 0; i < MM_CANDIDATE_COUNT; ++i)
        str_bytes += mm_strlen(g_mm_candidates[i].name) + 1;
    out->candidate_count = MM_CANDIDATE_COUNT;
    out->page_count = MM_PAGE_COUNT;
    out->rows_per_page = MM_ROWS_PER_PAGE;
    out->cat_count = MM_CAT_COUNT;
    out->items[0] = s ? (unsigned)s->item_count[0] : 0;
    out->items[1] = s ? (unsigned)s->item_count[1] : 0;
    out->mem_candidates = (unsigned)sizeof(g_mm_candidates);
    out->mem_strings = str_bytes;
    out->mem_state = (unsigned)sizeof(my_menu_state_t);
    out->mem_static_total = out->mem_candidates + out->mem_strings +
                            (unsigned)sizeof(g_fb) + out->mem_state;
}

/* ============ 数据侧节点 API 抽象（mock 供 QEMU/宿主；实机地址见头注） ============ */
typedef struct {
    int selected_sr;
    int last_set_sr;
    int bind_count;
    int refresh_count;
} mm_mock_menu_t;

OV_DATA static mm_mock_menu_t g_mock;
OV_DATA static const mm_node_api_t *g_api;
OV_DATA static void *g_menu;

static mm_mock_menu_t *mock_of(void *menu)
{
    return menu ? (mm_mock_menu_t *)menu : &g_mock;   /* menu=NULL 时用共享 mock 态 */
}

static int mock_getSRNumSelectedItem(void *menu)
{
    mm_mock_menu_t *m = mock_of(menu);
    return m ? m->selected_sr : -1;
}

static const char *mock_getSubItemBySRNum(void *menu, int sr)
{
    (void)menu; (void)sr;
    return "MOCK_SUBITEM";       /* 占位名（mock 数据侧） */
}

static int mock_setItemSelectedBySRNum(void *menu, int sr)
{
    /* ★ B39 死路（KNOWN_BUGS.md:265）：实机此调用返回 1 但屏幕毫无变化，
     * pnode 不是弹层高亮依赖的当前项；MTF2 写 menu+0x1fc 后再单独 apply。
     * mock 只记账不仿真高亮；实机侧【禁止】接线此槽。 */
    mm_mock_menu_t *m = mock_of(menu);
    if (m) m->last_set_sr = sr;
    return 1;                    /* 与实机一致：返回 1（成功）但无视觉效果 */
}

static int mock_binding(void *menu)
{
    mm_mock_menu_t *m = mock_of(menu);
    if (m) m->bind_count++;
    return 0;
}

static void mock_refreshTabsAndHeader(void *menu)
{
    (void)menu;
}

static void mock_refresh(void *menu, int flags)
{
    mm_mock_menu_t *m = mock_of(menu);
    (void)flags;
    if (m) m->refresh_count++;
}

static const mm_node_api_t g_mock_api = {
    mock_getSRNumSelectedItem,
    mock_getSubItemBySRNum,
    mock_setItemSelectedBySRNum,   /* B39 死路占位 */
    mock_binding,
    mock_refreshTabsAndHeader,
    mock_refresh
};

const mm_node_api_t *mm_node_api_mock(void) { return &g_mock_api; }

void mm_node_bind(const mm_node_api_t *api, void *menu)
{
    g_api = api;
    g_menu = menu;
    if (g_api && g_api->binding) g_api->binding(g_menu);
}

/* ============ 设置持久化桩（纯内存 + 钩子；实机走原厂设置存储） ============ */
OV_DATA static mm_persist_fn g_persist_fn;
OV_DATA static void *g_persist_ctx;

void mm_persist_set_hook(mm_persist_fn fn, void *ctx)
{
    g_persist_fn = fn;
    g_persist_ctx = ctx;
}

int mm_persist(const my_menu_state_t *s)
{
    /* 无钩子：纯内存空操作（预览/实机默认）。宿主注入文件写实现产出
     * evidence/host-preview-r4/my_menu_settings.txt；实机走【原厂设置存储】通道，不自造格式。 */
    if (g_persist_fn) return g_persist_fn(g_persist_ctx, s);
    return 0;
}
