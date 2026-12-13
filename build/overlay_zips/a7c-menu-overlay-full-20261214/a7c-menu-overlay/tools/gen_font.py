#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""gen_font.py — 预渲染菜单叠层所需字形 → src/glyph_data.h
用法: python3 tools/gen_font.py <src目录> [字体路径]
字形口径: 8-bit alpha 位图, 三档字号(LG=26 面包屑/值, MD=22 行名, SM=18 子页签/底栏)。
度量: getmask2 的 offset（行顶 anchor 'la' 参考系），advance=字宽。
"""
import sys, os, glob, re
from PIL import ImageFont

SIZE_LG, SIZE_MD, SIZE_SM = 26, 22, 18
FONT_CANDIDATES = [
    r"C:\Windows\Fonts\msyh.ttc",
    r"C:\Windows\Fonts\msyhbd.ttc",
    r"C:\Windows\Fonts\simhei.ttf",
    r"C:\Windows\Fonts\simsun.ttc",
    r"/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    r"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
]

def find_font(override=None):
    if override and os.path.isfile(override):
        return override
    for p in FONT_CANDIDATES:
        if os.path.isfile(p):
            return p
    raise SystemExit("no CJK font found")

def collect_chars(srcdir):
    chars = set()
    for path in glob.glob(os.path.join(srcdir, "*.h")) + glob.glob(os.path.join(srcdir, "*.c")):
        text = open(path, encoding="utf-8").read()
        for m in re.findall(r'"([^"]*)"', text):
            chars.update(m)
    for c in range(0x20, 0x7F):
        chars.add(chr(c))
    chars.update("★▶▼^·±×°—％")
    chars.discard("\n"); chars.discard("\t")
    return sorted(chars)

def u8(v):
    return max(0, min(255, int(v)))

def render_glyphs(font_path, size, chars):
    font = ImageFont.truetype(font_path, size)
    asc, desc = font.getmetrics()
    line_h = asc + desc
    recs = []
    blob = bytearray()
    for ch in chars:
        try:
            mask, (dx, dy) = font.getmask2(ch, mode="L")
            w, h = mask.size
        except Exception:
            w = h = 0
            dx = dy = 0
        adv = int(round(font.getlength(ch)))
        if w == 0 or h == 0:
            recs.append((ord(ch), 0, 0, 0, 0, max(adv, 1), 0))
            continue
        bmp = bytes(mask)
        if len(bmp) != w * h:
            bmp = (bmp[: w * h] + b"\0" * (w * h))[: w * h]
        recs.append((ord(ch), w, h, u8(dx), u8(dy), max(adv, 1), len(blob)))
        blob.extend(bmp)
        while len(blob) % 4:
            blob.append(0)
    return recs, bytes(blob), line_h, asc

def emit(out, name, recs, blob, line_h, asc):
    out.write(f"/* font size class {name}: {len(recs)} glyphs, line_h={line_h} asc={asc} */\n")
    out.write(f"static const glyph_rec_t g_{name}_recs[] = {{\n")
    for cp, w, h, xoff, yoff, adv, off in recs:
        out.write(f"{{{cp},{w},{h},{xoff},{yoff},{adv},{off}}},")
    out.write("\n};\n")
    out.write(f"static const unsigned char g_{name}_blob[] = {{\n")
    for i in range(0, len(blob), 24):
        out.write(",".join(str(b) for b in blob[i:i+24]) + ",")
    out.write("\n};\n")
    out.write(f"static const glyph_font_t g_font_{name} = {{g_{name}_recs, g_{name}_blob, "
              f"{len(recs)}, {line_h}, {asc}}};\n\n")

def main():
    srcdir = sys.argv[1] if len(sys.argv) > 1 else "src"
    font_path = find_font(sys.argv[2] if len(sys.argv) > 2 else None)
    chars = collect_chars(srcdir)
    print(f"font: {font_path}")
    print(f"chars: {len(chars)}")
    out = open(os.path.join(srcdir, "glyph_data.h"), "w", encoding="utf-8")
    out.write("/* glyph_data.h — 由 tools/gen_font.py 生成，请勿手改。\n")
    out.write(f" * 字体源: {os.path.basename(font_path)}（预渲染位图，非 Sony 字体；几何/观感对照见 docs/几何对照说明.md）\n")
    out.write(" * 每字形 8-bit alpha；xoff/yoff 为相对行顶文本原点的偏移（anchor=la 口径）。 */\n")
    out.write("#ifndef GLYPH_DATA_H\n#define GLYPH_DATA_H\n\n")
    out.write("typedef struct { unsigned cp; unsigned char w, h, xoff, yoff, adv; "
              "unsigned off; } glyph_rec_t;\n")
    out.write("typedef struct { const glyph_rec_t *recs; const unsigned char *blob; "
              "int count; int line_h; int asc; } glyph_font_t;\n\n")
    for name, size in (("lg", SIZE_LG), ("md", SIZE_MD), ("sm", SIZE_SM)):
        recs, blob, line_h, asc = render_glyphs(font_path, size, chars)
        emit(out, name, recs, blob, line_h, asc)
    out.write("#define FONT_LG (&g_font_lg)\n#define FONT_MD (&g_font_md)\n#define FONT_SM (&g_font_sm)\n\n")
    out.write("#endif /* GLYPH_DATA_H */\n")
    out.close()
    total = os.path.getsize(os.path.join(srcdir, "glyph_data.h"))
    print(f"written: {os.path.join(srcdir, 'glyph_data.h')} ({total} bytes)")

if __name__ == "__main__":
    main()
