#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""probe_movw_a1c.py — 补扫：movw rX,#0xA1C 字节级全量（修正流式反汇编漏扫）。"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from scan_param_write import (DEFAULT_LIB, find_func, func_starts, off_of,
                              sections, sig12, va_of)


def main():
    lib = DEFAULT_LIB
    d = open(lib, "rb").read()
    secs = sections(d)
    starts = func_starts(d, secs, 0x0010FD10, 0x00E47AEC)

    print("== movw rX,#0xA1C 字节级扫描 ==")
    for rd in range(16):
        pat = bytes([0x40, 0xF2, 0x1C, 0x50 | rd])
        pos = 0
        while True:
            i = d.find(pat, pos)
            if i < 0:
                break
            va, sec = va_of(secs, i)
            if va is not None:
                lo, hi = find_func(starts, va, 0x00E47AEC)
                print("  movw r%d,#0xA1C  VA 0x%08X (%s)  fn 0x%08X..0x%08X (%dB)"
                      % (rd, va, sec, lo, hi, hi - lo))
            pos = i + 1

    print("\n== 已知点字节核验 0x511FC6（ann_ss2 判读点） ==")
    fo = off_of(secs, 0x511FC6)
    print("  off=0x%X bytes=%s" % (fo, d[fo:fo + 4].hex() if fo is not None else "-"))

    print("\n== movw rX,#0x1EC / #0x305 字节级（⑤ 虚化 PARAMID，顺手） ==")
    for name, imm in (("0x1EC", 0x1EC), ("0x305", 0x305)):
        imm4 = (imm >> 12) & 0xF
        i_bit = (imm >> 11) & 1
        imm3 = (imm >> 8) & 0x7
        imm8 = imm & 0xFF
        hw1 = 0xF240 | (i_bit << 10) | imm4
        print("  %s: hw1=0x%04X hw2 base=0x%04X" % (name, hw1, (imm3 << 12) | imm8))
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
                    print("    movw r%d  VA 0x%08X  fn 0x%08X..0x%08X (%dB)"
                          % (rd, va, lo, hi, hi - lo))
                pos = j + 1

    print("\n== 12B 签名唯一性：Bkup_Write 双导出（复核） ==")
    for va, nm in ((0x16809D, "Bkup_Write"), (0x167F65, "Bkup_Write_Setting_Attr")):
        pat, n = sig12(d, secs, va)
        print("  %-28s VA 0x%08X sig=%s hits=%d" % (nm, va, pat.hex() if pat else "-", n))


if __name__ == "__main__":
    main()
