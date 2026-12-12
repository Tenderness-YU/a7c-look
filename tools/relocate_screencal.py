#!/usr/bin/env python3
"""把上游 ScreenCal.mod（waisiwei17 工程基线）重定位到我们工程的 libObj 基线。

依据（2026-12-12 实测推导，见 docs/屏幕校色_移植分析.md）：
  · 用我们工程 45 个已知 FN_* 函数去匹配它的 42 个重定位点，
    最佳位移 = 0x5A4C（16 个精确命中，全部是 UI 函数），
  · 钩子目标（对齐到偶地址）差 0x5A48 —— 与函数指针差 4，正常（thumb 位/对齐）。
所以：
    代码里的 libObj 函数引用  -= 0x5A4C
    头部钩子 target          -= 0x5A48
    viewUnified2 的引用保持不动（其基址由 core 在运行时按 maps bias 修正）

注意：改代码后必须重算头部 fnv1a_32，否则 core 判校验失败。

用法：
    python tools/relocate_screencal.py work/a7c203_payload/ScreenCal.mod \
        -o work/a7c203_payload/ScreenCal_ours.mod
"""
import argparse
import struct
import sys

SMOD_MAGIC = 0x444F4D53
RELOC_MAGIC = 0x31434C52          # 'RLC1'
LIBOBJ_LO, LIBOBJ_HI = 0x05D00000, 0x07190000
FN_SHIFT = 0x5A4C
HOOK_SHIFT = 0x5A48


def fnv1a_32(data: bytes) -> int:
    h = 0x811C9DC5
    for b in data:
        h = ((h ^ b) * 0x01000193) & 0xFFFFFFFF
    return h


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("-o", "--out", required=True)
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--fn-shift", default="0x5a4c", help="libObj 函数引用位移（默认 0x5A4C）")
    ap.add_argument("--hook-shift", default="", help="钩子目标位移（默认同 --fn-shift）")
    args = ap.parse_args()

    global FN_SHIFT, HOOK_SHIFT
    FN_SHIFT = int(args.fn_shift, 16)
    HOOK_SHIFT = int(args.hook_shift, 16) if args.hook_shift else FN_SHIFT
    d = bytearray(open(args.src, "rb").read())
    magic, ver, flags, name, code_size, fnv, bss, on_off, off_off, nhooks = \
        struct.unpack_from("<III32s6I", d, 0)
    if magic != SMOD_MAGIC or ver != 2:
        print("不是 SMOD v2 mod", file=sys.stderr)
        return 2

    code_off = 68 + nhooks * 40
    code = d[code_off:code_off + code_size]

    n_hook = 0
    for i in range(nhooks):
        o = 68 + i * 40
        tgt, psz, fixup = struct.unpack_from("<IBB", d, o)
        if LIBOBJ_LO <= tgt < LIBOBJ_HI:
            new = tgt - HOOK_SHIFT
            struct.pack_into("<I", d, o, new)
            n_hook += 1
            print("hook%d 0x%08x -> 0x%08x (size=%d fixup=%d)" % (i, tgt, new, psz, fixup))

    # 重定位站点：blob 在代码之后
    n_fn = 0
    if flags & 4:
        blob = bytes(d[code_off + code_size:])
        bmagic, nlib, nrel = struct.unpack_from("<IHH", blob, 0)
        if bmagic != RELOC_MAGIC:
            print("reloc blob 异常", file=sys.stderr)
            return 3
        p = 8
        for _ in range(nlib):
            lo, hi, nm = struct.unpack_from("<II24s", blob, p)
            p += 32
        rel = struct.unpack_from("<%dI" % nrel, blob, p)
        for off in rel:
            if off + 4 > code_size:
                continue
            v = struct.unpack_from("<I", code, off)[0]
            if LIBOBJ_LO <= v < LIBOBJ_HI:
                struct.pack_into("<I", d, code_off + off, v - FN_SHIFT)
                n_fn += 1

    new_fnv = fnv1a_32(bytes(d[code_off:code_off + code_size]))
    struct.pack_into("<I", d, 48, new_fnv)
    print("libObj 函数引用改写 %d 处，钩子 %d 处，fnv 0x%08x -> 0x%08x"
          % (n_fn, n_hook, fnv, new_fnv))
    if n_fn == 0 and n_hook == 0:
        print("警告：什么都没改，检查输入文件", file=sys.stderr)

    if args.dry_run:
        print("dry-run，不写文件")
        return 0
    open(args.out, "wb").write(bytes(d))
    print("已写出", args.out, len(d), "B")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
