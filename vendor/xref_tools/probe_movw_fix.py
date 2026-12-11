#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""probe_movw_fix.py — 修正版：movw #0xA1C（i=1 字节形）+ mov.w #0x1EC/#0x305 编码核验与扫。

编码依据（ARMv7-A Thumb-2，实测字节反推）：
  movw rd,#imm16   T1: 11110 i 100100 imm4 | 0 imm3 rd imm8
                    hw1 = 0xF240 | (i<<10) | imm4 ; hw2 = (imm3<<12)|(rd<<8)|imm8
                    0xA1C: i=1 imm4=0 imm3=2 imm8=0x1C → 40 F6 1C 2N
  mov.w rd,#imm    T2: 11110 i 00010 S 1111 | 0 imm3 rd imm8  (modified immediate)
                    hw1 ∈ {F04F,F05F,F44F,F45F} ; 旋转公式以实测字节反推为准
"""
import os
import struct
import sys

import capstone

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from scan_param_write import (DEFAULT_LIB, find_func, func_starts, off_of,
                              sections, va_of)

MD = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_THUMB)
MD.detail = True


def thumb_expand_imm(i, imm3, imm8):
    """ThumbExpandImm —— 两公式都算，输出对照。"""
    unrot = imm8
    rot_a = ((imm3 << 1) | i) & 0xF          # 公式 A：rot = imm3:i（0-15）
    rot_b = (2 * ((imm3 << 1) | i)) & 0x1F   # 公式 B：rot = 2*imm3:i（0-30，偶数）
    def ror(v, n):
        n &= 31
        return ((v >> n) | (v << (32 - n))) & 0xFFFFFFFF
    return ror(unrot, rot_a), ror(unrot, rot_b)


def scan_movw_imm(d, secs, starts, imm):
    """movw 字节级全量（两 i 形态都扫）。"""
    hits = []
    i_bit = (imm >> 11) & 1
    imm4 = (imm >> 12) & 0xF
    imm3 = (imm >> 8) & 0x7
    imm8 = imm & 0xFF
    hw1 = 0xF240 | (i_bit << 10) | imm4
    b1, b2 = hw1 & 0xFF, (hw1 >> 8) & 0xFF
    for rd in range(16):
        hw2 = (imm3 << 12) | (rd << 8) | imm8
        pat = bytes([b1, b2, hw2 & 0xFF, (hw2 >> 8) & 0xFF])
        pos = 0
        while True:
            j = d.find(pat, pos)
            if j < 0:
                break
            va, sec = va_of(secs, j)
            if va is not None and sec == ".text":
                lo, hi = find_func(starts, va, 0x00E47AEC)
                hits.append((va, rd, lo, hi))
            pos = j + 1
    return hits


def scan_movw_halves(d, secs, starts, imm_lo8, imm_hi_filter=None):
    """mov.w 编码扫描：先扫 4 种 hw1，再解 hw2 过滤目标立即数。"""
    hits = []
    hw1_list = [0xF04F, 0xF05F, 0xF44F, 0xF45F]
    for hw1 in hw1_list:
        pat = bytes([hw1 & 0xFF, (hw1 >> 8) & 0xFF])
        pos = 0
        while True:
            j = d.find(pat, pos)
            if j < 0:
                break
            if j + 4 <= len(d):
                hw2 = struct.unpack_from("<H", d, j + 2)[0]
                if (hw2 >> 15) == 0:          # bit15 必为 0
                    imm3 = (hw2 >> 12) & 0x7
                    rd = (hw2 >> 8) & 0xF
                    imm8 = hw2 & 0xFF
                    i_bit = (hw1 >> 10) & 1
                    ok8 = (imm_lo8 is None) or (imm8 == imm_lo8)
                    if ok8:
                        va, sec = va_of(secs, j)
                        if va is not None and sec == ".text":
                            val_a, val_b = thumb_expand_imm(i_bit, imm3, imm8)
                            if imm_hi_filter is None or val_a == imm_hi_filter or val_b == imm_hi_filter:
                                lo, hi = find_func(starts, va, 0x00E47AEC)
                                hits.append((va, rd, val_a, val_b, lo, hi))
            pos = j + 1
    return hits


def main():
    d = open(DEFAULT_LIB, "rb").read()
    secs = sections(d)
    starts = func_starts(d, secs, 0x0010FD10, 0x00E47AEC)

    print("== 0. 已知点字节反推（0x511FC6 movw r1,#0xA1C / 0x732340 附近 mov.w） ==")
    for va in (0x511FC6, 0x732340, 0x73239A):
        fo = off_of(secs, va)
        print("  0x%08X off=0x%X bytes=%s" % (va, fo if fo is not None else -1,
                                               d[fo:fo + 4].hex() if fo is not None else "-"))

    print("\n== 1. movw rX,#0xA1C（修正 i=1）==")
    for va, rd, lo, hi in scan_movw_imm(d, secs, starts, 0xA1C):
        print("  movw r%d  VA 0x%08X  fn 0x%08X..0x%08X (%dB)" % (rd, va, lo, hi, hi - lo))

    print("\n== 2. movw rX,#0x305（⑤ 控制模式 PARAMID）==")
    for va, rd, lo, hi in scan_movw_imm(d, secs, starts, 0x305):
        print("  movw r%d  VA 0x%08X  fn 0x%08X..0x%08X (%dB)" % (rd, va, lo, hi, hi - lo))

    print("\n== 3. mov.w rX,#0x1EC（⑤ 虚化档位 PARAMID，modified-immediate）==")
    hits = scan_movw_halves(d, secs, starts, imm_lo8=None, imm_hi_filter=0x1EC)
    for va, rd, va_val, vb_val, lo, hi in hits:
        print("  mov.w r%d  VA 0x%08X  valA=0x%X valB=0x%X  fn 0x%08X..0x%08X (%dB)"
              % (rd, va, va_val, vb_val, lo, hi, hi - lo))
    if not hits:
        print("  （modified-immediate 公式 A/B 均未命中 → 改用函数级反汇编找 0x1EC 加载点）")

    print("\n== 4. 顺手：mov.w rX,#0x305 可能形态 ==")
    hits = scan_movw_halves(d, secs, starts, imm_lo8=None, imm_hi_filter=0x305)
    for va, rd, va_val, vb_val, lo, hi in hits[:20]:
        print("  mov.w r%d  VA 0x%08X  valA=0x%X valB=0x%X  fn 0x%08X..0x%08X (%dB)"
              % (rd, va, va_val, vb_val, lo, hi, hi - lo))


if __name__ == "__main__":
    main()
