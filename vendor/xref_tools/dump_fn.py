#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""dump_fn.py — 按 .ARM.exidx 函数边界反汇编 + 字面量字符串解析（prep 线本地版）。"""
import os
import struct
import sys

import capstone
from capstone.arm import ARM_OP_IMM, ARM_OP_MEM, ARM_OP_REG, ARM_REG_PC

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from scan_param_write import (DEFAULT_LIB, find_func, func_starts, off_of,
                              sections)

MD = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_THUMB)
MD.detail = True

KNOWN_BL = {
    0x4184D4: "ParamRead4",
    0x110F90: "param_find",
    0x110F88: "param_getval(+0x10)",
    0x110F48: "param_wrap_ctor?",
    0x511F9C: "pvt_SetParamSoftSkinEffectLevel",
    0x5F5890: "softskin_apply_msg",
    0x10D108: "ObjMsg::AddParam(overload)",
    0x10B304: "ObjMsg::ObjMsg(cat,id)",
    0x16809D: "BackupManager::Bkup_Write",
    0x167F65: "BackupManager::Bkup_Write_Setting_Attr",
    0x108C44: "operator new",
    0x10A424: "ParamStd dtor",
    0x10BE84: "ParamStd<int,7> ctor",
}


def align4(x):
    return (x + 3) & ~3


def cstr(d, va, n=70, secs=None):
    fo = va
    if secs is not None:
        f = off_of(secs, va)
        if f is not None:
            fo = f
    if not (0 <= fo < len(d)):
        return "?"
    if not (32 <= d[fo] < 127):
        return ""
    e = d.find(b"\0", fo)
    return d[fo:e][:n].decode("latin-1", "replace")


def resolve_lit(d, ins, window):
    if ins.mnemonic != "ldr" or not ins.operands or len(ins.operands) < 2:
        return None
    ops = ins.operands
    if ops[1].type != ARM_OP_MEM:
        return None
    m = ops[1].mem
    if m.base != ARM_REG_PC:
        return None
    lit = align4(ins.address + 4) + m.disp
    if not (0 <= lit + 4 <= len(d)):
        return None
    val = struct.unpack_from("<I", d, lit)[0]
    reg = ops[0].reg
    tgt = None
    for ni in window:
        if ni.address > ins.address + 0x10:
            break
        if ni.mnemonic in ("add", "add.w") and ni.operands and len(ni.operands) >= 2:
            if ni.operands[0].type == ARM_OP_REG and ni.operands[0].reg == reg:
                src = ni.operands[1]
                if src.type == ARM_OP_REG and src.reg == ARM_REG_PC:
                    tgt = (align4(ni.address + 4) + val) & 0xFFFFFFFF
                    break
    return val, tgt


def main():
    addrs = [int(a, 16) for a in sys.argv[1:]]
    d = open(DEFAULT_LIB, "rb").read()
    secs = sections(d)
    starts = func_starts(d, secs, 0x0010FD10, 0x00E47AEC)
    for addr in addrs:
        lo, hi = find_func(starts, addr, 0x00E47AEC)
        print("\n" + "=" * 84)
        print("addr 0x%08X -> function 0x%08X..0x%08X (%d B)" % (addr, lo, hi, hi - lo))
        print("=" * 84)
        insns = list(MD.disasm(d[lo:hi], lo))
        for i, ins in enumerate(insns):
            mark = ""
            if ins.mnemonic in ("movw", "movt"):
                mark = "   <<< " + ins.mnemonic.upper() + " " + ins.op_str
            elif ins.mnemonic in ("bl", "blx") and ins.operands and ins.operands[0].type == ARM_OP_IMM:
                t = ins.operands[0].imm & ~1
                nm = KNOWN_BL.get(t, "")
                mark = "   -> 0x%X %s" % (t, nm)
            elif ins.mnemonic == "ldr":
                r = resolve_lit(d, ins, insns[i + 1:i + 4])
                if r:
                    val, tgt = r
                    if tgt is not None:
                        s = cstr(d, tgt, secs=secs)
                        mark = '   ; 0x%X "%s"' % (tgt, s[:60])
                    else:
                        mark = "   ; lit 0x%X" % val
            print("  0x%08X  %-10s %-30s%s" % (ins.address, ins.mnemonic, ins.op_str, mark))


if __name__ == "__main__":
    main()
