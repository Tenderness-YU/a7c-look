#!/usr/bin/env python3
"""ppm2png.py — 目录内 PPM 批量转 PNG（并删除 PPM 可选）"""
import sys, os, glob
from PIL import Image

d = sys.argv[1]
del_ppm = "--del" in sys.argv
for p in glob.glob(os.path.join(d, "*.ppm")):
    img = Image.open(p)
    out = p[:-4] + ".png"
    img.save(out)
    print("png:", out)
    if del_ppm:
        os.remove(p)
