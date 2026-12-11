#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""probe_ptr_table.py — 搜字符串 VA 的 32 位指针字（R_ARM_ABS32 表引用），
定位 PARAMID 名字表 / SET/ACT 通道 id。
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from scan_param_write import DEFAULT_LIB, sections, va_of


def find_word(d, word, secs):
    out = []
    pos = 0
    b = struct.pack("<I", word)
    while True:
        i = d.find(b, pos)
        if i < 0:
            break
        va, sec = va_of(secs, i)
        out.append((i, va, sec))
        pos = i + 1
    return out


def cstr(d, fo_or_va_as_off, n=60):
    try:
        end = d.find(b"\0", fo_or_va_as_off)
        return d[fo_or_va_as_off:end][:n].decode("latin-1", "replace")
    except Exception:
        return "?"


def main():
    d = open(DEFAULT_LIB, "rb").read()
    secs = sections(d)
    targets = [
        ("ActionSetSoftSkinEffectLevel", 0x00F7B6BE),
        ("ActionSetSoftSkinEffectLevelCmp", 0x00F7B781),
        ("PARAMID_SOFT_SKIN_EFFECT_LEVEL", 0x010E8496),
        ("PARAMID_SOFT_SKIN_EFFECT_LEVEL_SET", 0x010E84B5),
        ("PARAMID_SOFT_SKIN_EFFECT_LEVEL_ACT", 0x010E84D8),
        ("PARAMID_BACKGROUND_DEFOCUS_LEVEL", 0x010E8475),
        ("PARAMID_BACKGROUND_DEFOCUS_CONTROL", 0x010F1706),
        ("PARAMID_BACKGROUND_DEFOCUS_CONTROL_SET", 0x010F1729),
        ("PARAMID_BACKGROUND_DEFOCUS_CONTROL_ACT", 0x010F1750),
        ("PARAMID Not Found (PARAMID_DATA_SOFT_SKIN_EFFECT_LEVEL)", 0x00F85F9C),
        ("PARAMID (PARAMID_DATA_SOFT_SKIN_EFFECT_LEVEL):", 0x00F85FD4),
    ]
    # 注意：pm_skin.txt 的 VA 可能与本次段表换算略有出入——以 find_str 复测为准
    # 先按实测重找字符串 VA
    def str_va(sub):
        pat = sub.encode()
        i = d.find(pat)
        if i < 0:
            return None
        va, sec = va_of(secs, i)
        return va

    print("== 字符串 VA 实测 + 指针字搜索 ==")
    for name, oldva in targets:
        va = str_va(name.split("(")[0][:40]) or str_va(name[:40])
        if va is None:
            # 宽松：取前 24 字符
            va = str_va(name[:24])
        print("\n-- %s  (旧标 0x%X) 实测 VA %s" % (name[:50], oldva, hex(va) if va else "未找到"))
        if va is None:
            continue
        for fo, pva, sec in find_word(d, va, secs):
            print("   ptr@file+0x%X  VA %s (%s)" % (fo, hex(pva) if pva else "-", sec))
            # 看邻域：表结构探测（前后 8 个字）
            base = fo - 32
            for k in range(0, 80, 4):
                w = struct.unpack_from("<I", d, base + k)[0]
                mark = " <<<" if base + k == fo else ""
                # 尝试当指针读字符串
                s = ""
                if 0x10000 < w < 0x2000000:
                    wfo = None
                    for sg in secs:
                        if sg["type"] in (1, 8) and sg["addr"] and sg["addr"] <= w < sg["addr"] + sg["size"]:
                            wfo = sg["off"] + (w - sg["addr"])
                            break
                    if wfo and wfo < len(d) and 32 <= d[wfo] < 127:
                        s = " -> " + cstr(d, wfo, 40)
                print("     +0x%02X: 0x%08X%s%s" % (k, w, mark, s))


if __name__ == "__main__":
    main()
