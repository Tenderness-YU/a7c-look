/* overlay_render.c — 仿 A7C II 菜单叠层自绘渲染（R1 骨架）
 * 几何/配色口径：docs/几何对照说明.md（对参照页 566/567/300 采样定标）
 *  * 顶栏面包屑+页码 / 8 分类侧栏 / 数字子页签 / 48px 大条目列表 /
 *   ▶ 下钻标记 / 选中行整行橙色高亮 / 滚动提示 / 底部操作栏。
 * 字体为预渲染位图（gen_font.py），非 Sony 字体——观感对照见 docs。
 */
#include "overlay_render.h"
#include "glyph_data.h"
#include <string.h>

/* ---- 调色板（RGBA4444 量化口径，采样自参照页） ---- */
#define C_BLACK   0x000000
#define C_LISTBG  0x222222
#define C_WHITE   0xDDDDDD
#define C_ORANGE  0xDD6600
#define C_SELFILL 0xAA3300
#define C_GREY    0x777777
#define C_DARKTXT 0x111111

#ifdef OV_MOD_BUILD
/* SMOD v2：可写数据放 .text 段（loader 将 code+bss 映射为同一 RWX 块，
 * menu_a7c2 .text.zdata 同款范式）——静态符号 PC 相对访问，零 GOT/绝对重定位。 */
#define OV_DATA __attribute__((section(".text.ovdata"), used, aligned(4)))
OV_DATA static unsigned char g_fb[OV_FB_W * OV_FB_H * 3];
OV_DATA static int g_clip_x = OV_FB_W;
#else
static unsigned char g_fb[OV_FB_W * OV_FB_H * 3];
static int g_clip_x = OV_FB_W;   /* 文本硬裁剪（子页签名按参照在列表边截断） */
#endif

/* 本地拷贝（避免 PLT/GOT 引用，SMOD 红线） */
static void ov_copy(void *dst, const void *src, unsigned n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    while (n--) *d++ = *s++;
}

static void put_px(int x, int y, unsigned rgb, unsigned char a)
{
    unsigned char *p;
    if (x < 0 || x >= OV_FB_W || y < 0 || y >= OV_FB_H) return;
    if (x >= g_clip_x) return;
    p = &g_fb[(y * OV_FB_W + x) * 3];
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
    for (j = 0; j < h; ++j)
        for (i = 0; i < w; ++i)
            put_px(x + i, y + j, rgb, 255);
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

static unsigned darken(unsigned rgb, int num, int den)
{
    unsigned r = ((rgb >> 16) & 255) * num / den;
    unsigned g = ((rgb >> 8) & 255) * num / den;
    unsigned b = (rgb & 255) * num / den;
    return (r << 16) | (g << 8) | b;
}

/* ---- 文本 ---- */
static const glyph_rec_t *glyph_find(const glyph_font_t *f, unsigned cp)
{
    int lo = 0, hi = f->count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (f->recs[mid].cp == cp) return &f->recs[mid];
        if (f->recs[mid].cp < cp) lo = mid + 1;
        else hi = mid - 1;
    }
    return NULL;
}

/* UTF-8 解码一个字符，返回字节数 */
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
            x += f->asc; /* 缺字跳宽 */
        }
        s += n;
    }
}

static void draw_text_right(const glyph_font_t *f, const char *s, int xright, int ytop, unsigned rgb)
{
    draw_text(f, s, xright - text_width(f, s), ytop, rgb);
}

static int text_ytop(const glyph_font_t *f, int cy)
{
    return cy - f->line_h / 2;
}

/* ---- 自绘图标（近似 Sony 风格；不平移任何资源） ---- */
static void icon_star(int cx, int cy, unsigned rgb)
{
    static const char *g = "★";
    draw_text(FONT_LG, g, cx - 13, cy - 13, rgb);
}

static void icon_house(int cx, int cy, unsigned rgb)
{
    int i, j;
    for (j = 0; j < 8; ++j)                      /* 屋顶三角 */
        for (i = -j; i <= j; ++i)
            put_px(cx + i, cy - 10 + j, rgb, 255);
    fill_rect(cx - 8, cy - 1, 17, 11, rgb);      /* 屋身 */
    fill_rect(cx - 2, cy + 3, 5, 7, C_DARKTXT);  /* 门 */
}

static void icon_camera(int cx, int cy, unsigned rgb)
{
    fill_round_rect(cx - 11, cy - 6, 22, 14, 2, rgb);
    fill_rect(cx - 5, cy - 9, 10, 3, rgb);       /* 顶棱 */
    fill_rect(cx - 4, cy - 2, 8, 6, C_DARKTXT);  /* 镜头 */
}

static void icon_exp(int cx, int cy, unsigned rgb)
{
    draw_text(FONT_LG, "±", cx - 12, cy - 13, rgb);
}

static void icon_af(int cx, int cy, unsigned rgb)
{
    draw_text(FONT_SM, "AF", cx - 11, cy - 9, rgb);
}

static void icon_play(int cx, int cy, unsigned rgb)
{
    int i, j;
    for (j = -9; j <= 9; ++j) {
        int w = 9 - (j < 0 ? -j : j) * 9 / 10;
        for (i = 0; i < w; ++i) put_px(cx - 4 + i, cy + j, rgb, 255);
    }
}

static void icon_globe(int cx, int cy, unsigned rgb)
{
    int i, j;
    for (j = -9; j <= 9; ++j)
        for (i = -9; i <= 9; ++i)
            if (i * i + j * j <= 90 && i * i + j * j >= 58)
                put_px(cx + i, cy + j, rgb, 255);
    for (i = -9; i <= 9; ++i) { put_px(cx + i, cy, rgb, 255); }
    for (j = -6; j <= 6; ++j) { put_px(cx, cy + j, rgb, 255); }
}

static void icon_gear(int cx, int cy, unsigned rgb)
{
    int i, j;
    for (j = -9; j <= 9; ++j)
        for (i = -9; i <= 9; ++i)
            if (i * i + j * j <= 85 && i * i + j * j >= 34)
                put_px(cx + i, cy + j, rgb, 255);
    fill_rect(cx - 2, cy - 12, 4, 5, rgb);
    fill_rect(cx - 2, cy + 7, 4, 5, rgb);
    fill_rect(cx - 12, cy - 2, 5, 4, rgb);
    fill_rect(cx + 7, cy - 2, 5, 4, rgb);
    fill_rect(cx - 3, cy - 3, 6, 6, C_DARKTXT);
}

static void sidebar_icon(int idx, int cx, int cy, unsigned rgb)
{
    switch (idx) {
    case 0: icon_star(cx, cy, rgb); break;
    case 1: icon_house(cx, cy, rgb); break;
    case 2: icon_camera(cx, cy, rgb); break;
    case 3: icon_exp(cx, cy, rgb); break;
    case 4: icon_af(cx, cy, rgb); break;
    case 5: icon_play(cx, cy, rgb); break;
    case 6: icon_globe(cx, cy, rgb); break;
    default: icon_gear(cx, cy, rgb); break;
    }
}

/* 行内小图标：18px 抽象「条目」徽记；has_icon 项加相机+齿轮标记（566/300 形态近似） */
static void row_icon(int x, int cy, int has_marker, unsigned rgb, unsigned dim)
{
    fill_round_rect(x, cy - 9, 18, 18, 3, dim);
    fill_rect(x + 4, cy - 4, 10, 2, rgb);
    fill_rect(x + 4, cy, 10, 2, rgb);
    fill_rect(x + 4, cy + 4, 6, 2, rgb);
    if (has_marker) {
        fill_round_rect(x + 11, cy + 3, 7, 7, 2, rgb);
    }
}

static void draw_chevron(int cx, int cy, int down, unsigned rgb)
{
    int i, j;
    for (j = 0; j < 8; ++j) {
        int half = down ? (7 - j) : j;   /* ▼ 上宽下窄 */
        for (i = -half; i <= half; ++i)
            put_px(cx + i, cy + j, rgb, 255);
    }
}

/* 行右端 ▶ 下钻箭头（矢量三角，字形库无 U+25B6） */
static void draw_right_tri(int x, int cy, int size, unsigned rgb)
{
    int i, j;
    for (j = -size; j <= size; ++j) {
        int w = size - (j < 0 ? -j : j) * size / (size + 1);
        for (i = 0; i < w; ++i)
            put_px(x + i, cy + j, rgb, 255);
    }
}

/* ---- 主渲染 ---- */
void ov_render(unsigned char *rgb, const menu_state_t *s)
{
    const menu_category_t *cat = &g_menu[s->category];
    const menu_page_t *pg;
    int cursor, scroll, i, num, den;
    int name_x = 176, icon_x = 150, value_right = 628;

    g_clip_x = OV_FB_W;
    fill_rect(0, 0, OV_FB_W, OV_FB_H, C_LISTBG);
    fill_rect(0, 0, OV_FB_W, OV_TOPBAR_H, C_BLACK);
    fill_rect(0, OV_BOTTOM_Y, OV_FB_W, OV_FB_H - OV_BOTTOM_Y, C_BLACK);

    if (!s->visible) {
        /* 关闭态：交还原厂（chocotan 环境无原生菜单合成，按黑场记录） */
        draw_text(FONT_MD, "overlay closed (handed back to native menu)",
                  120, 230, C_GREY);
        ov_copy(rgb, g_fb, OV_FB_W * OV_FB_H * 3);
        return;
    }

    pg = menu_current_page(s);
    cursor = s->depth ? s->child_cursor : s->cursor;
    scroll = s->depth ? s->child_scroll : s->scroll;

    /* 顶栏：面包屑（分类 › 子页）+ 页码 n/m */
    {
        char crumb[96];
        unsigned n = 0, k;
        const char *parts[5];
        int nparts = 0;
        parts[nparts++] = cat->crumb_name;
        if (s->depth || cat->page_count > 1) parts[nparts++] = pg->name;
        crumb[0] = 0;
        for (k = 0; k < (unsigned)nparts; ++k) {
            const char *p = parts[k];
            if (k) { crumb[n++] = ' '; crumb[n++] = '>'; crumb[n++] = ' '; }
            while (*p && n < sizeof crumb - 4) crumb[n++] = *p++;
        }
        crumb[n] = 0;
        draw_text(FONT_LG, crumb, 8, (OV_TOPBAR_H - FONT_LG->line_h) / 2, C_WHITE);
        menu_page_screen_index(s, &num, &den);
        {
            char pn[24];
            int m = 0, t;
            char tmp[12];
            t = 0; { int v = num; do { tmp[t++] = (char)('0' + v % 10); v /= 10; } while (v); }
            while (t) pn[m++] = tmp[--t];
            pn[m++] = '/';
            t = 0; { int v = den; do { tmp[t++] = (char)('0' + v % 10); v /= 10; } while (v); }
            while (t) pn[m++] = tmp[--t];
            pn[m] = 0;
            draw_text_right(FONT_LG, pn, OV_FB_W - 8, (OV_TOPBAR_H - FONT_LG->line_h) / 2, C_WHITE);
        }
    }

    /* 侧栏：8 分类图标块 */
    for (i = 0; i < g_menu_category_count; ++i) {
        int cy = OV_LIST_TOP + i * OV_ROW_H + OV_ROW_H / 2;
        unsigned accent = g_menu[i].accent;
        unsigned bg = (i == s->category) ? accent : darken(accent, 3, 10);
        unsigned fg = (i == s->category) ? C_DARKTXT : C_WHITE;
        fill_round_rect(4, cy - 19, 56, 38, 5, bg);
        sidebar_icon(i, 32, cy, fg);
    }

    /* 子页签列：数字徽记 + 名称（名称在列表边硬裁剪，566 参照形态） */
    for (i = 0; i < cat->page_count && i < OV_VISIBLE_ROWS; ++i) {
        int cy = OV_LIST_TOP + i * OV_ROW_H + OV_ROW_H / 2;
        int active = (!s->depth && i == s->subtab);
        unsigned accent = cat->accent;
        unsigned badge = active ? accent : darken(accent, 3, 10);
        char num[2] = {(char)('1' + i), 0};
        fill_round_rect(68, cy - 11, 22, 22, 3, badge);
        draw_text(FONT_SM, num, 68 + 11 - 4, cy - 9, C_WHITE);
        g_clip_x = OV_LIST_X;
        draw_text(FONT_SM, cat->pages[i].name, 94, text_ytop(FONT_SM, cy),
                  active ? C_WHITE : C_GREY);
        g_clip_x = OV_FB_W;
    }

    /* 大条目列表：48px 行 */
    for (i = 0; i < OV_VISIBLE_ROWS; ++i) {
        int idx = scroll + i;
        int y = OV_LIST_TOP + i * OV_ROW_H;
        int cy = y + OV_ROW_H / 2;
        const menu_item_t *it;
        unsigned txt, val, dim;
        if (idx >= pg->item_count) break;
        it = &pg->items[idx];
        if (idx == cursor) {
            fill_rect(OV_LIST_X, y, OV_FB_W - OV_LIST_X, OV_ROW_H, C_SELFILL);
        }
        if (it->kind == ITEM_DISABLED) {
            txt = C_GREY; val = C_GREY; dim = darken(C_GREY, 4, 10);
        } else if (idx == cursor) {
            txt = C_WHITE; val = C_WHITE; dim = darken(C_WHITE, 3, 10);
        } else {
            txt = C_WHITE; val = C_ORANGE; dim = darken(C_WHITE, 2, 10);
        }
        row_icon(icon_x, cy, it->has_icon, txt, dim);
        {
            /* 名称截断到值区前 */
            char name[64];
            unsigned n = 0;
            const char *p = it->name;
            int maxw = (it->value || it->kind == ITEM_ARROW) ? 300 : 420;
            while (*p && n < sizeof name - 4) { name[n++] = *p++; }
            name[n] = 0;
            while (text_width(FONT_MD, name) > maxw && n > 4) {
                /* 按 UTF-8 字符边界截断后加省略号 */
                while (n > 0 && ((unsigned char)name[n - 1] & 0xC0) == 0x80) --n;
                if (n > 0) --n;
                name[n] = 0;
                name[n++] = '\xE2'; name[n++] = '\x80'; name[n++] = '\xA6'; /* … */
                name[n] = 0;
            }
            draw_text(FONT_MD, name, name_x, text_ytop(FONT_MD, cy), txt);
        }
        if (it->value) {
            draw_text_right(FONT_MD, it->value, value_right, text_ytop(FONT_MD, cy), val);
        }
        if (it->kind == ITEM_ARROW) {
            draw_right_tri(value_right - 14, cy, 7, idx == cursor ? C_WHITE : C_ORANGE);
        }
    }

    /* 滚动提示 */
    if (scroll > 0) draw_chevron(388, OV_LIST_TOP + 2, 0, C_WHITE);
    if (scroll + OV_VISIBLE_ROWS < pg->item_count) draw_chevron(388, OV_CHEVRON_Y, 1, C_WHITE);

    /* 底部操作栏：页面 / 删除·? / MENU 关闭 */
    {
        int cy = OV_BOTTOM_Y + (OV_FB_H - OV_BOTTOM_Y) / 2;
        /* 页面（拨盘图标 + 文本） */
        fill_round_rect(262, cy - 10, 20, 20, 4, C_WHITE);
        fill_rect(266, cy - 4, 12, 2, C_BLACK);
        fill_rect(266, cy, 12, 2, C_BLACK);
        fill_rect(266, cy + 4, 8, 2, C_BLACK);
        draw_text(FONT_MD, "页面", 288, text_ytop(FONT_MD, cy), C_WHITE);
        /* 删除·? */
        fill_round_rect(396, cy - 10, 16, 20, 2, C_WHITE);
        fill_rect(399, cy - 14, 10, 4, C_WHITE);
        draw_text(FONT_MD, "?", 420, text_ytop(FONT_MD, cy), C_WHITE);
        /* MENU 关闭 */
        fill_round_rect(524, cy - 10, 54, 20, 3, C_WHITE);
        draw_text(FONT_SM, "MENU", 528, text_ytop(FONT_SM, cy), C_BLACK);
        draw_text(FONT_MD, "关闭", 584, text_ytop(FONT_MD, cy), C_WHITE);
    }

    ov_copy(rgb, g_fb, OV_FB_W * OV_FB_H * 3);
}

void ov_rgb888_to_rgba4444(const unsigned char *rgb, unsigned char *out)
{
    unsigned i;
    for (i = 0; i < OV_FB_W * OV_FB_H; ++i) {
        unsigned r = rgb[i * 3] >> 4, g = rgb[i * 3 + 1] >> 4, b = rgb[i * 3 + 2] >> 4;
        unsigned word = (r << 12) | (g << 8) | (b << 4) | 15;
        out[i * 2] = (unsigned char)(word & 255);
        out[i * 2 + 1] = (unsigned char)(word >> 8);
    }
}
