# -*- coding: utf-8 -*-
"""从官方 MenuTouchPlus v22 重新生成「守卫版」触控 mod（MenuTouchFull.mod, 12,004 B d6477d74…）。

做什么：
  1. 校验输入是官方 MenuTouchPlus v22（sha256 34f2c452…）；
  2. 在触摸松手路径 0xF84 把 `cmp r6,#0; beq.w 0x14F6` 改成 `bl 0x2BB8; nop`；
  3. 代码尾追加 64 B 守卫 cave（out/cave/guard_plus2.bin）：
       access("/tmp_bt/mlv2/a7c2_vis", 0) == 0  → 覆盖菜单可见 → 直接返回 0x14F6（不介入）
       否则                                      → 走原逻辑 0xF8A
  4. 追加 cave 后 SMOD 的 BSS 基址 = code_base + code_size 变大 0x40，
     所以 45 处 BSS 引用常量统一 +0x40；
  5. code_size 0x2BB8→0x2BF8、FNV-1a32 校验重算、模块名改「触控」（保持行序，A7C2_SC_ROW=2）；
  6. smod.validate_payload 校验 + 反汇编核对。

用法（在仓库根目录）：
  python tools/build_touch_guard_from_plus.py \
      --plus <官方 MenuTouchPlus.mod 路径> \
      --out artifacts/sd/mods/MenuTouchFull.mod
"""
import argparse
import hashlib
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "build" / "fw203adapter"))
import smod  # noqa: E402

from capstone import CS_ARCH_ARM, CS_MODE_LITTLE_ENDIAN, CS_MODE_THUMB, Cs  # noqa: E402
from capstone.arm import ARM_OP_MEM, ARM_REG_PC  # noqa: E402

OFFICIAL_V22_SHA = "34f2c4520ab1aab40dc6ba4c4446191f6fa47fb119a0877920eeac1effd38caf"
GUARD_SHA = "d6477d74bc3cca79af2634b62175b83a41148ede675f8d2cb94514ca4564fc99"
MOD_NAME = "触控"


def find_add_pc_refs(code: bytes):
    """找出所有 `ldr rX,[pc,#x]; add rX,pc` 形式的常量引用。

    返回 (bss_refs, table_refs, unknown)：
      bss_refs: [(lit_slot, old_value, add_pc_offset)]，其目标 == code_size（BSS 基址）
      table_refs: [(lit_slot, old_value, add_pc_offset, target)]，目标在 code 内部
    """
    cs = len(code)
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_LITTLE_ENDIAN)
    md.detail = True
    adds = {}
    for off in range(0, cs - 1, 2):
        w = struct.unpack_from("<H", code, off)[0]
        n = 4 if (w >> 11) in (0x1D, 0x1E, 0x1F) else 2
        ins = list(md.disasm(code[off:off + min(n, cs - off)], off, count=1))
        if not ins:
            continue
        i = ins[0]
        if i.mnemonic.startswith("add") and "pc" in i.op_str:
            adds[off] = i
    ldr_cache = {}

    def ldr_before(off, rt):
        key = (off, rt)
        if key in ldr_cache:
            return ldr_cache[key]
        for back in range(2, 24, 2):
            p = off - back
            if p < 0:
                break
            for j in md.disasm(code[p:p + 4], p, count=1):
                if not j.mnemonic.startswith("ldr") or "[pc" not in j.op_str:
                    continue
                if j.op_str.split(",")[0].strip() != rt:
                    continue
                op = j.operands[1]
                if op.type == ARM_OP_MEM and op.mem.base == ARM_REG_PC:
                    slot = ((p + 4) & ~3) + op.mem.disp
                    if slot + 4 <= cs:
                        ldr_cache[key] = (p, slot, struct.unpack_from("<I", code, slot)[0])
                        return ldr_cache[key]
        ldr_cache[key] = None
        return None

    bss_refs, table_refs, unknown = [], [], []
    for off in sorted(adds):
        ins = adds[off]
        rt = ins.op_str.split(",")[0].strip()
        ld = ldr_before(off, rt)
        if not ld:
            unknown.append((off, ins.mnemonic, ins.op_str))
            continue
        p, slot, v = ld
        tgt = (off + 4) + v
        if tgt == cs:
            bss_refs.append((slot, v, off))
        elif 0 <= tgt < cs:
            table_refs.append((slot, v, off, tgt))
        else:
            unknown.append((off, ins.mnemonic, ins.op_str, "target=%#x" % tgt))
    return bss_refs, table_refs, unknown


def fnv1a32(b: bytes) -> int:
    h = 0x811C9DC5
    for x in b:
        h = ((h ^ x) * 0x01000193) & 0xFFFFFFFF
    return h


def enc_bl(A, T):
    off = T - (A + 4)
    imm = off & 0x1FFFFFF
    S = (imm >> 24) & 1
    I1 = (imm >> 23) & 1
    I2 = (imm >> 22) & 1
    J1 = (~(I1 ^ S)) & 1
    J2 = (~(I2 ^ S)) & 1
    return struct.pack("<HH",
                       0xF000 | (S << 10) | ((imm >> 12) & 0x3FF),
                       0xD000 | (J1 << 13) | (J2 << 11) | ((imm >> 1) & 0x7FF))


def enc_bw(A, T):
    off = T - (A + 4)
    imm = off & 0x1FFFFFF
    S = (imm >> 24) & 1
    I1 = (imm >> 23) & 1
    I2 = (imm >> 22) & 1
    J1 = (~(I1 ^ S)) & 1
    J2 = (~(I2 ^ S)) & 1
    return struct.pack("<HH",
                       0xF000 | (S << 10) | ((imm >> 12) & 0x3FF),
                       0x9000 | (J1 << 13) | (J2 << 11) | ((imm >> 1) & 0x7FF))


def build_guard(blob: bytes, cave: bytes) -> bytes:
    assert hashlib.sha256(blob).hexdigest() == OFFICIAL_V22_SHA, "输入不是官方 MenuTouchPlus v22 (34f2c452…)"
    r = smod.validate_payload("v22", blob)
    assert r["code_size"] == 0x2BB8, hex(r["code_size"])
    co = r["code_offset"]
    code = bytearray(blob[co:co + r["code_size"]])
    old_cs = len(code)

    bss_refs, table_refs, unknown = find_add_pc_refs(bytes(code))
    assert not unknown, unknown

    assert len(cave) == 64
    G = len(cave)
    cave_off = old_cs
    cave = bytearray(cave)
    cave[0x16:0x1A] = enc_bw(cave_off + 0x16, 0x14F6)
    cave[0x1A:0x1E] = enc_bw(cave_off + 0x1A, 0xF8A)
    cave[0x22:0x26] = enc_bw(cave_off + 0x22, 0x14F6)

    orig = bytes.fromhex("002e00f0b682")  # cmp r6,#0 ; beq.w 0x14F6
    assert code[0xF84:0xF8A] == orig, code[0xF84:0xF8A].hex()
    code[0xF84:0xF8A] = enc_bl(0xF84, cave_off) + b"\x00\xbf"  # bl cave ; nop
    code += cave
    new_cs = len(code)
    assert new_cs == old_cs + G

    for slot, old, addaddr in bss_refs:
        struct.pack_into("<I", code, slot, old + G)
        assert (addaddr + 4) + (old + G) == new_cs
    for slot, old, addaddr, tgt in table_refs:
        assert struct.unpack_from("<I", code, slot)[0] == old

    out = bytearray(blob[:co] + bytes(code) + blob[co + old_cs:])
    struct.pack_into("<I", out, 0x2C, new_cs)                # code_size
    struct.pack_into("<I", out, 0x30, fnv1a32(bytes(code)))  # code checksum
    nb = MOD_NAME.encode("utf-8")
    out[0x0C:0x2C] = nb + b"\x00" * (32 - len(nb))           # 模块名（行序用）
    r2 = smod.validate_payload("v22_guard", bytes(out))
    assert r2["code_size"] == new_cs and len(r2["hooks"]) == 5 and r2["bss_size"] == 672
    return bytes(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--plus", required=True, help="官方 MenuTouchPlus.mod（11,940 B, 34f2c452…）")
    ap.add_argument("--cave", default=str(ROOT / "out" / "cave" / "guard_plus2.bin"))
    ap.add_argument("--out", default=str(ROOT / "artifacts" / "sd" / "mods" / "MenuTouchFull.mod"))
    a = ap.parse_args()
    out = build_guard(Path(a.plus).read_bytes(), Path(a.cave).read_bytes())
    sha = hashlib.sha256(out).hexdigest()
    print("built", len(out), sha)
    print("matches recorded guard sha:", sha == GUARD_SHA)
    Path(a.out).write_bytes(out)
    print("wrote", a.out)


if __name__ == "__main__":
    main()