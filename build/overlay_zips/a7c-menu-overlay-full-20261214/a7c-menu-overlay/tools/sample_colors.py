#!/usr/bin/env python3
"""Sample pixel colors from A7C II reference pages for palette calibration."""
import sys
from PIL import Image

BASE = r"C:\Users\周珏\Documents\kimi\workspace\a7c2-menu-reference\pages"

PROBES = {
    "566-对焦-对焦区域.png": {
        "topbar_bg": (320, 12),
        "crumb_text": (36, 15),
        "pagenum_text": (598, 15),
        "sidebar_star_cell": (32, 52),
        "sidebar_house_cell": (32, 104),
        "sidebar_camera_cell": (32, 155),
        "sidebar_exp_cell": (32, 207),
        "sidebar_afmf_active": (32, 262),
        "sidebar_play_cell": (32, 312),
        "sidebar_net_cell": (32, 364),
        "sidebar_setup_cell": (32, 415),
        "subtab_badge_1": (82, 68),
        "subtab_badge_text": (82, 68),
        "list_bg": (300, 410),
        "row_name_text": (200, 68),
        "row_value_orange": (618, 228),
        "row_value_white": (560, 68),
        "selected_row_fill": (300, 332),
        "selected_row_text": (200, 332),
        "disabled_row_text": (240, 176),
        "bottombar_bg": (100, 455),
        "bottom_text": (330, 455),
        "separator_line": (300, 94),
    },
    "300-拍摄-快门-静音.png": {
        "sidebar_camera_active": (32, 155),
        "sidebar_exp_cell": (32, 207),
        "sidebar_afmf_cell": (32, 262),
        "subtab_badge_inactive": (82, 68),
        "subtab_badge_6_active": (82, 330),
        "selected_row_fill": (300, 66),
        "row_value_orange": (580, 122),
    },
}

for fname, probes in PROBES.items():
    img = Image.open(f"{BASE}\\{fname}").convert("RGB")
    print(f"== {fname} size={img.size}")
    for name, (x, y) in probes.items():
        r, g, b = img.getpixel((x, y))
        print(f"  {name:26s} ({x:3d},{y:3d}) #{r:02X}{g:02X}{b:02X}")
