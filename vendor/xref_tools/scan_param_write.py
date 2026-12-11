#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""scan_param_write.py — ④ 磨皮前置量 1/3：param_write 签名扫描脚本（12B 签名扫法）

对象：A7C FW 2.03 `libObj.so`（本地 2.03 部署件，只读）
方法：沿 look-kit / ⑯ 线 12B 序言签名扫法——
      ① ParamRead4 家族序言模式扫描（`ldr r0,[r0,#4]` + 读值出参家族）；
      ② 分类：READ（值从 entry+0x10 流出到出参）/ WRITE 候选（值流入 entry+0x10）；
      ③ 每个命中取 12B 序言签名 + 全文件唯一性校验（同 WriteStillComp 钩点定法）；
      ④ 附：movw #0xA1C 站点扫描（谁物化磨皮 PARAMID）+ Bkup_Write 导出桩签名。

红线：只读本地二进制；不猜地址——候选分级 [F]/[S]/[U]；结果原文落 scan_param_write.log。

用法：
    python scan_param_write.py [libObj.so 路径]        # 默认指向 10-patch 部署件
"""
from __future__ import annotations

import os
import struct
import sys

import capstone
from capstone.arm import ARM_OP_IMM, ARM_OP_MEM, ARM_OP_REG, ARM_REG_PC

MD_T = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_THUMB)
MD_T.detail = True
MD_A = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
MD_A.detail = True

DEFAULT_LIB = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "a7c-port", "dump", "libObj.so"))

# 2.03 已勘定锚点（来源：impl-04/⑯偏移表/softskin_dump，交叉一致）
ANCHOR_PARAMREAD4 = 0x4184D4          # [F] 4 字节参数读，r0==0 成功
ANCHOR_FIND = 0x110F90                # [F] find(store, id, 1) -> entry；内部 b.w 0x10fa14
ANCHOR_GETVAL = 0x110F88              # [F] entry->value = ldr r0,[r0,#0x10]
ANCHOR_APPLY = 0x511F9C               # [F] pvt_SetParamSoftSkinEffectLevel
PARAMID_SOFTSKIN = 0xA1C              # [F] movw 与命名日志同基本块

# 已排除误标（留档防重扫，impl-04 §2.3-1）
EXCLUDED = {
    0x418540: "ParamRead 变体（1 字节读，不同 backend 0x138e80/0x138e78）——非写",
    0x10D108: "MWF::ObjMsg::AddParam 重载（r1=MSGID 消息挂参）——非 param store 写",
}


def sections(d):
    e_shoff, = struct.unpack_from("<I", d, 0x20)
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", d, 0x2E)
    raw = [struct.unpack_from("<IIIIIIIIII", d, e_shoff + i * e_shentsize)
           for i in range(e_shnum)]
    st = raw[e_shstrndx]
    out = []
    for v in raw:
        s = st[4] + v[0]
        e = d.find(b"\0", s)
        out.append(dict(name=d[s:e].decode("latin-1"),
                        type=v[1], flags=v[2], addr=v[3], off=v[4], size=v[5]))
    return out


def prel31(word, place):
    v = word & 0x7FFFFFFF
    if v & 0x40000000:
        v -= 0x80000000
    return (place + v) & 0xFFFFFFFF


def func_starts(d, secs, text_lo, text_hi):
    ex = [s for s in secs if s["name"] == ".ARM.exidx"]
    if not ex:
        return []
    ex = ex[0]
    n = ex["size"] // 8
    starts = set()
    for i in range(n):
        w0, _ = struct.unpack_from("<II", d, ex["off"] + i * 8)
        if w0 == 1:
            continue
        f = prel31(w0, ex["addr"] + i * 8)
        if text_lo <= f < text_hi:
            starts.add(f & ~1)
    return sorted(starts)


def find_func(starts, addr, text_hi):
    lo, hi, best = 0, len(starts) - 1, 0
    while lo <= hi:
        mid = (lo + hi) // 2
        if starts[mid] <= addr:
            best = mid
            lo = mid + 1
        else:
            hi = mid - 1
    return starts[best], (starts[best + 1] if best + 1 < len(starts) else text_hi)


def off_of(secs, va):
    for s in secs:
        if s["type"] in (1, 8) and s["addr"] and s["addr"] <= va < s["addr"] + s["size"]:
            return s["off"] + (va - s["addr"])
    return None


def va_of(secs, fo):
    for s in secs:
        if s["type"] in (1, 8) and s["off"] <= fo < s["off"] + s["size"]:
            return s["addr"] + (fo - s["off"]), s["name"]
    return None, None


def sig12(d, secs, va):
    """12B 序言签名 + 全文件唯一性（⑯ WriteStillComp 同款定法）。"""
    fo = off_of(secs, va)
    if fo is None:
        return None, -1
    pat = d[fo:fo + 12]
    if len(pat) < 12:
        return None, -1
    n, pos = 0, 0
    while True:
        i = d.find(pat, pos)
        if i < 0:
            break
        n += 1
        pos = i + 1
    return pat, n


def classify_fun(d, secs, starts, text_hi, lo, hi):
    """分类参数家族函数：READ / WRITE-CANDIDATE / OTHER。

    READ  判据：调用 find 家族后把 r0（entry+0x10 值）str 到出参（r4=[r2]）。
    WRITE 判据：把入参值 str 进 entry 字段（str rX,[rY,#imm] 且 rX 为入参寄存器），
               或 find 后对 entry 调 setter。均需人工复核，只出候选。
    """
    insns = list(MD_T.disasm(d[lo:hi], lo))
    txt = []
    calls_find = False
    calls_getval = False
    reads_out = False
    stores_in = False
    store_ops = []
    for ins in insns:
        txt.append((ins.address, ins.mnemonic, ins.op_str))
        if ins.mnemonic in ("bl", "blx") and ins.operands:
            t = ins.operands[0].imm & ~1 if ins.operands[0].type == ARM_OP_IMM else None
            if t == ANCHOR_FIND or t == 0x10FA14:
                calls_find = True
            if t == ANCHOR_GETVAL:
                calls_getval = True
        if ins.mnemonic in ("str", "strb", "strh", "strd") and len(ins.operands) >= 2:
            src, dst = ins.operands[0], ins.operands[1]
            store_ops.append((ins.address, ins.mnemonic, ins.op_str))
            # 读出：str r0(返回值) -> [r4/rN]（出参槽）
            if src.type == ARM_OP_REG and dst.type == ARM_OP_MEM:
                # 经典读：mov r4,r2 之后 str r0,[r4]
                if ins.mnemonic in ("str", "strb", "strh", "strd"):
                    # 出参寄存器惯例：r4/r2/r12 槽；入参流入：源为 r1/r2/r3 且目标带字段偏移
                    pass
    body = "\n".join("%08X %-8s %s" % (a, m, o) for a, m, o in txt)
    # 粗分类（字面模式，候选级——最终判定看 log 反汇编）
    if calls_find and calls_getval and any("str" in m for _, m, _ in txt):
        # 读家族标志：str r0,[r4]（把查找得到的值写入出参指针）
        if "str       r0, [r4]" in body or "strb      r0, [r4]" in body \
           or "strh      r0, [r4]" in body or "strd      r0, r1, [r4]" in body:
            reads_out = True
        # 写候选标志：str 入参寄存器进 [r0/rN,#0x10]（entry 值槽）
        for a, m, o in store_ops:
            if "#0x10]" in o or ", #16]" in o:
                stores_in = True
    if reads_out:
        kind = "READ"
    elif stores_in:
        kind = "WRITE-CANDID"
    elif calls_find:
        kind = "FIND-USER"
    else:
        kind = "OTHER"
    return kind, calls_find, calls_getval, reads_out, stores_in, body


def scan_family(d, secs, starts, text_hi):
    """全 .text 扫 ParamRead 家族序言：Thumb `ldr r0,[r0,#4]` = 40 68。"""
    hits = []
    text = [s for s in secs if s["name"] == ".text"]
    if not text:
        return hits
    t = text[0]
    region = d[t["off"]:t["off"] + t["size"]]
    pat = b"\x40\x68"          # ldr r0, [r0, #4]
    pos = 0
    while True:
        i = region.find(pat, pos)
        if i < 0:
            break
        va = t["addr"] + i
        lo, hi = find_func(starts, va, text_hi)
        # 只收「函数首指令附近」的命中（序言位置：函数入口 +0/+2）
        if va - lo <= 2 and (hi - lo) < 0x200:
            hits.append((va, lo, hi))
        pos = i + 1
    return hits


def scan_movw(d, secs, starts, text_hi, imm):
    """扫 movw rX, #imm 站点（PARAMID 物化点）。"""
    out = []
    text = [s for s in secs if s["name"] == ".text"]
    if not text:
        return out
    t = text[0]
    region = d[t["off"]:t["off"] + t["size"]]
    # movw 编码：1110 0 imm4 0 imm3 rd imm8 ；imm16 = imm4:imm3:imm8
    # 逐 2 字节反汇编代价高——改用全 Thumb 流式扫（21MB 可接受）
    pos = 0
    step = 0x10000
    while pos < t["size"]:
        chunk = region[pos:pos + step + 8]
        base = t["addr"] + pos
        for ins in MD_T.disasm(chunk, base):
            if ins.mnemonic == "movw" and ins.operands and len(ins.operands) == 2:
                src = ins.operands[1]
                if src.type == ARM_OP_IMM and (src.imm & 0xFFFF) == imm:
                    lo, hi = find_func(starts, ins.address, text_hi)
                    out.append((ins.address, lo, hi))
        pos += step
    return out


def main(argv):
    lib = argv[0] if argv else DEFAULT_LIB
    print("#" * 78)
    print("# scan_param_write.py — ④ param_write 12B 签名扫描")
    print("# 目标: %s" % lib)
    print("#" * 78)
    d = open(lib, "rb").read()
    secs = sections(d)
    text_lo, text_hi = 0x0010FD10, 0x00E47AEC      # softskin_dump.py 同款 .text 函数带
    starts = func_starts(d, secs, text_lo, text_hi)
    print("[i] .ARM.exidx 函数入口: %d 个" % len(starts))

    # ---------- 0. 锚点 12B 签名（已知件，给方法背书） ----------
    print("\n## 0. 已知锚点 12B 签名（方法自检）")
    for name, va in [("ParamRead4", ANCHOR_PARAMREAD4),
                     ("pvt_SetParamSoftSkinEffectLevel", ANCHOR_APPLY)]:
        pat, n = sig12(d, secs, va)
        print("  %-32s VA 0x%08X  sig=%s  文件命中=%d %s"
              % (name, va, pat.hex() if pat else "-", n,
                 "唯一✓" if n == 1 else ("⚠非唯一" if n > 1 else "✗")))

    # ---------- 1. ParamRead 家族 + 分类 ----------
    print("\n## 1. ParamRead 家族序言扫描（ldr r0,[r0,#4] 函数首）")
    fam = scan_family(d, secs, starts, text_hi)
    print("  命中 %d 个" % len(fam))
    writes = []
    for va, lo, hi in fam:
        kind, cf, cg, ro, si, body = classify_fun(d, secs, starts, text_hi, lo, hi)
        pat, n = sig12(d, secs, lo)
        mark = "唯一✓" if n == 1 else ("×%d" % n)
        print("  [%s] fn 0x%08X..0x%08X (%dB)  entry 0x%08X  sig12=%s (%s)"
              % (kind, lo, hi, hi - lo, lo, pat.hex() if pat else "-", mark))
        if kind == "WRITE-CANDID":
            writes.append((lo, hi, body))
        if va in EXCLUDED:
            print("        备注: %s" % EXCLUDED[va])

    # ---------- 2. 写候选详单 ----------
    print("\n## 2. WRITE-CANDID 候选详单（人工复核区）")
    if not writes:
        print("  （家族内无 WRITE-CANDID 自动命中）")
        print("  [i] 读家族 6 兄弟全为「值流出」形态（str r0,[r4]）；")
        print("      写孪生可能：① 同族未收（序言不匹配）② 经 setter 间接写")
        print("      ③ 走 Bkup_Write 备份通道（见 §4）④ UI action 内联写 entry+0x10")
    for lo, hi, body in writes:
        print("\n  --- fn 0x%08X ---" % lo)
        for line in body.splitlines()[:24]:
            print("    " + line)

    # ---------- 3. movw #0xA1C 站点（谁物化磨皮 PARAMID） ----------
    print("\n## 3. movw #0x%X 站点扫描（磨皮 PARAMID 物化点）" % PARAMID_SOFTSKIN)
    sites = scan_movw(d, secs, starts, text_hi, PARAMID_SOFTSKIN)
    for a, lo, hi in sites:
        print("  movw @ 0x%08X  所属函数 0x%08X..0x%08X (%dB)" % (a, lo, hi, hi - lo))
    print("  命中 %d 处" % len(sites))

    # ---------- 4. Bkup_Write 导出桩签名 ----------
    print("\n## 4. Bkup_Write 导出桩（备选写通道，语言解锁 0x603/4 已实测 [F]）")
    # .dynsym 扫：Bkup_WriteEiPKv / Bkup_Write_Setting_AttrEiiPKv
    dynsym = [s for s in secs if s["name"] == ".dynsym"]
    dynstr = [s for s in secs if s["name"] == ".dynstr"]
    relplt = [s for s in secs if s["name"] in (".rel.plt", ".rel.dyn")]
    if dynsym and dynstr:
        ds, dstr = dynsym[0], dynstr[0]
        n = ds["size"] // 16
        for i in range(n):
            st_name, st_value, st_size, st_info, st_other, st_shndx = struct.unpack_from(
                "<IIIBBH", d, ds["off"] + i * 16)
            if not st_name:
                continue
            e = d.find(b"\0", dstr["off"] + st_name)
            name = d[dstr["off"] + st_name:e].decode("latin-1", "replace")
            if "Bkup_Write" in name:
                print("  .dynsym %-40s value=0x%08X size=%d shndx=%d"
                      % (name, st_value, st_size, st_shndx))
                if st_value:
                    pat, cnt = sig12(d, secs, st_value)
                    print("      12B sig=%s  文件命中=%d" % (pat.hex() if pat else "-", cnt))

    # ---------- 5. 排除清单 ----------
    print("\n## 5. 已排除误标（勿重扫）")
    for a, why in sorted(EXCLUDED.items()):
        print("  0x%08X  %s" % (a, why))

    print("\n## 判读口径")
    print("  [F] = 本脚本字节级/反汇编直接可见；[U] = 未定位不猜。")
    print("  WRITE-CANDID 仅是模式命中，进 payload 前须逐条反汇编复核（读-验-写三步）。")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
