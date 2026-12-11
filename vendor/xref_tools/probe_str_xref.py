#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""probe_str_xref.py — PC 相对字符串引用扫描：定位 Action/写入路径函数。

模式：ldr rX,[pc,#d] ; add rX,pc  →  池中 delta = str_va - align4(add_site+4)
"""
import os
import struct
import sys

import capstone
from capstone.arm import ARM_OP_MEM, ARM_OP_REG, ARM_REG_PC

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from scan_param_write import DEFAULT_LIB, find_func, func_starts, sections

MD = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_THUMB)
MD.detail = True


def align4(x):
    return (x + 3) & ~3


def find_str_va(d, substr):
    """全文件搜字符串 VA（.rodata 视作 vaddr==off 近似；用节表换算更稳）。"""
    secs = sections(d)
    out = []
    pos = 0
    pat = substr.encode()
    while True:
        i = d.find(pat, pos)
        if i < 0:
            break
        for s in secs:
            if s["type"] in (1, 8) and s["off"] <= i < s["off"] + s["size"]:
                va = s["addr"] + (i - s["off"])
                end = d.find(b"\0", i)
                out.append((va, s["name"], d[i:end][:80].decode("latin-1", "replace")))
                break
        pos = i + 1
    return out


def scan_xrefs(d, secs, starts, target_va, lo=0x0010FD10, hi=0x00E47AEC):
    """扫 .text 内 ldr rX,[pc]; add rX,pc → target_va 的引用点。"""
    text = [s for s in secs if s["name"] == ".text"][0]
    region = d[text["off"]:text["off"] + text["size"]]
    hits = []
    # 策略：扫全 .text 找 add rX,pc（字节面），再回溯 ldr 字面量
    # add rX,pc Thumb: add rd,pc = 0x44 0x44|rd 形态 —— 直接流式反汇编分段跑
    pos = 0
    step = 0x8000
    while pos < t_size(text):
        chunk = region[pos:pos + step + 16]
        base = text["addr"] + pos
        insns = list(MD.disasm(chunk, base))
        for i, ins in enumerate(insns):
            if ins.mnemonic in ("add", "add.w") and ins.operands and len(ins.operands) >= 2:
                op0, op1 = ins.operands[0], ins.operands[1]
                if op0.type == ARM_OP_REG and op1.type == ARM_OP_REG and op1.reg == ARM_REG_PC:
                    # 回看最多 6 条指令找 ldr rX,[pc,#d]
                    for j in range(1, 7):
                        if i - j < 0:
                            break
                        prev = insns[i - j]
                        if prev.mnemonic != "ldr" or not prev.operands or len(prev.operands) < 2:
                            continue
                        if prev.operands[0].type != ARM_OP_REG or prev.operands[0].reg != op0.reg:
                            continue
                        mem = prev.operands[1]
                        if mem.type != ARM_OP_MEM:
                            continue
                        m = mem.mem
                        if m.base != ARM_REG_PC:
                            continue
                        lit = align4(prev.address + 4) + m.disp
                        fo = lit - text["addr"] + text["off"] if text["addr"] <= lit < text["addr"] + text["size"] else None
                        if fo is None or fo + 4 > len(d):
                            continue
                        delta = struct.unpack_from("<i", d, fo)[0]
                        tgt = (align4(ins.address + 4) + delta) & 0xFFFFFFFF
                        if tgt == target_va:
                            fn_lo, fn_hi = find_func(starts, ins.address, hi)
                            hits.append((ins.address, prev.address, fn_lo, fn_hi))
                        break
        pos += step
    return hits


def t_size(text):
    return text["size"]


def main():
    subs = sys.argv[1:] or ["ActionSetSoftSkinEffectLevel"]
    d = open(DEFAULT_LIB, "rb").read()
    secs = sections(d)
    starts = func_starts(d, secs, 0x0010FD10, 0x00E47AEC)
    for sub in subs:
        print("\n== 字符串搜索: %r ==" % sub)
        for va, sec, s in find_str_va(d, sub):
            print("  VA 0x%08X (%s)  %r" % (va, sec, s))
            xs = scan_xrefs(d, secs, starts, va)
            if not xs:
                print("    （.text 内无 ldr+add,pc 直接引用）")
            for a, ld, lo, hi in xs:
                print("    xref: ldr@0x%08X add@0x%08X  fn 0x%08X..0x%08X (%dB)" % (ld, a, lo, hi, hi - lo))
    return 0


if __name__ == "__main__":
    sys.exit(main())
