#!/usr/bin/env python3
"""Region histogram sampling of A7C II reference pages (RGBA4444-quantized palette)."""
from PIL import Image
import collections

BASE = r"C:\Users\周珏\Documents\kimi\workspace\a7c2-menu-reference\pages"

REGIONS = {
    "566-对焦-对焦区域.png": {
        "sidebar cell 1 (star)":       (8, 36, 58, 84),
        "sidebar cell 2 (house)":      (8, 88, 58, 136),
        "sidebar cell 3 (camera)":     (8, 140, 58, 188),
        "sidebar cell 4 (exp)":        (8, 192, 58, 240),
        "sidebar cell 5 (AFMF active)": (8, 244, 58, 292),
        "sidebar cell 6 (play)":       (8, 296, 58, 344),
        "sidebar cell 7 (net)":        (8, 348, 58, 396),
        "sidebar cell 8 (setup)":      (8, 400, 58, 430),
        "subtab badge 1":              (70, 52, 96, 82),
        "subtab name area":            (98, 52, 134, 82),
        "list row 1 (value area)":     (500, 48, 636, 92),
        "list row 3 disabled text":    (150, 152, 460, 196),
        "selected row fill":           (140, 310, 500, 352),
        "list bg (gap rows)":          (150, 398, 500, 428),
        "top bar":                     (240, 2, 380, 28),
        "bottom bar":                  (60, 436, 240, 474),
        "crumb text pixels":           (8, 2, 230, 28),
    },
    "300-拍摄-快门-静音.png": {
        "sidebar cell 3 (camera active)": (8, 140, 58, 188),
        "sidebar cell 5 (afmf inactive)": (8, 244, 58, 292),
        "subtab badge 1 (inactive)":      (70, 52, 96, 82),
        "subtab badge 6 (active)":        (70, 314, 96, 344),
        "selected row fill":              (140, 44, 500, 88),
        "row2 value orange":              (540, 100, 636, 144),
    },
}

def top_colors(img, box, n=4):
    crop = img.crop(box)
    cnt = collections.Counter(crop.getdata())
    total = sum(cnt.values())
    out = []
    for (r, g, b), c in cnt.most_common(n):
        out.append(f"#{r:02X}{g:02X}{b:02X} {100.0*c/total:.1f}%")
    return out

for fname, regions in REGIONS.items():
    img = Image.open(f"{BASE}\\{fname}").convert("RGB")
    print(f"== {fname}")
    for name, box in regions.items():
        print(f"  {name:30s} {', '.join(top_colors(img, box))}")
