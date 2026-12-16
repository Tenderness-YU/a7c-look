# -*- coding: utf-8 -*-
"""在官方 v22 产物上追加“菜单可见时不介入”守卫 cave。
关键：SMOD 的 BSS 基址 = code_base + code_size，追加 cave 后必须把所有 BSS 引用常量 +G。"""
import struct, hashlib, sys
from pathlib import Path
import build_v22 as bv, smod

ROOT = Path("G:/mtp_v22_work")
OUT = ROOT / "release_guard"
OUT.mkdir(exist_ok=True)

def fnv1a32(b):
    h = 0x811c9dc5
    for x in b:
        h = ((h ^ x) * 0x01000193) & 0xffffffff
    return h

def enc_bl(A, T):
    off = T - (A + 4); imm = off & 0x1ffffff
    S = (imm >> 24) & 1; I1 = (imm >> 23) & 1; I2 = (imm >> 22) & 1
    J1 = (~(I1 ^ S)) & 1; J2 = (~(I2 ^ S)) & 1
    return struct.pack("<HH", 0xF000 | (S << 10) | ((imm >> 12) & 0x3ff),
                       0xD000 | (J1 << 13) | (J2 << 11) | ((imm >> 1) & 0x7ff))

def enc_bw(A, T):
    off = T - (A + 4); imm = off & 0x1ffffff
    S = (imm >> 24) & 1; I1 = (imm >> 23) & 1; I2 = (imm >> 22) & 1
    J1 = (~(I1 ^ S)) & 1; J2 = (~(I2 ^ S)) & 1
    return struct.pack("<HH", 0xF000 | (S << 10) | ((imm >> 12) & 0x3ff),
                       0x9000 | (J1 << 13) | (J2 << 11) | ((imm >> 1) & 0x7ff))

def main():
    src = (ROOT / "mtf_new/MenuTouchFull_FW203_adapter051.mod").read_bytes()
    patched_base = bv.apply_blank_back(src)
    blob, info = bv.build_plus(patched_base, 0x0c)
    assert hashlib.sha256(blob).hexdigest().startswith("34f2c4520ab1"), "v22 复现失败"
    print("v22 official reproduced:", len(blob), hashlib.sha256(blob).hexdigest()[:12])

    r = smod.validate_payload("v22", blob)
    assert r["code_size"] == 0x2BB8
    co = r["code_offset"]
    code = bytearray(blob[co:co + r["code_size"]])
    old_cs = len(code)
    bss_refs, table_refs, unknown = bv.find_add_pc_refs(bytes(code))
    print("bss_refs", len(bss_refs), "table_refs", len(table_refs), "unknown", unknown)
    assert not unknown

    cave = bytearray(open("G:/AI项目/2026-11-30-20-57-47/a7c-look/out/cave/guard_plus2.bin", "rb").read())
    assert len(cave) == 64
    G = len(cave)
    cave_off = old_cs
    # cave 内三个占位 B.W：p1=0x16->0x14F6, p2=0x1A->0xF8A, p3=0x22->0x14F6
    cave[0x16:0x1a] = enc_bw(cave_off + 0x16, 0x14f6)
    cave[0x1a:0x1e] = enc_bw(cave_off + 0x1a, 0xf8a)
    cave[0x22:0x26] = enc_bw(cave_off + 0x22, 0x14f6)
    # 入口补丁 0xF84: cmp r6,#0; beq.w 0x14F6 (6B) -> bl cave; nop
    orig = bytes.fromhex("002e00f0b682")
    assert code[0xf84:0xf8a] == orig, code[0xf84:0xf8a].hex()
    code[0xf84:0xf8a] = enc_bl(0xf84, cave_off) + b"\x00\xbf"
    # 追加 cave
    code += cave
    new_cs = len(code)
    assert new_cs == old_cs + G
    # 修正全部 BSS 引用常量 +G
    for slot, old, addaddr in bss_refs:
        struct.pack_into("<I", code, slot, old + G)
        tgt = (addaddr + 4) + (old + G)
        assert tgt == new_cs, (hex(addaddr), hex(old), hex(tgt), hex(new_cs))
    # 校验 table_refs 不变
    for slot, old, addaddr, tgt in table_refs:
        assert struct.unpack_from("<I", code, slot)[0] == old

    co = r["code_offset"]
    blob2 = bytearray(blob[:co] + bytes(code) + blob[co + old_cs:])
    struct.pack_into("<I", blob2, 0x2c, new_cs)
    struct.pack_into("<I", blob2, 0x30, fnv1a32(bytes(code)))
    blob2 = bytes(blob2)
    # 官方 smod 再校验
    r2 = smod.validate_payload("v22_guard", blob2)
    assert r2["code_size"] == new_cs and len(r2["hooks"]) == 5 and r2["bss_size"] == 672
    print("guard smod validate OK; code_size", hex(new_cs), "sha", hashlib.sha256(blob2).hexdigest()[:12])

    # 反汇编验证关键点
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
    for ins in md.disasm(bytes(code[0xf7c:0xf90]), 0xf7c):
        print("  0x%04x %-8s %s" % (ins.address, ins.mnemonic, ins.op_str))
    for ins in md.disasm(bytes(code[cave_off:cave_off + 0x28]), cave_off):
        print("  0x%04x %-8s %s" % (ins.address, ins.mnemonic, ins.op_str))
    out = OUT / "MenuTouchPlus_v22_guard.mod"
    out.write_bytes(blob2)
    print("wrote", out, len(blob2), hashlib.sha256(blob2).hexdigest())

if __name__ == "__main__":
    main()
