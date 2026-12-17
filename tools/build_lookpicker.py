#!/usr/bin/env python3
"""Rebuild LookPicker.mod (FW 2.03, double-press FN to open overlay) from repo source.

Sources live in fw202_src/mods/look_picker/ (persist+touchfix 12-16 source + FN double-click).
Toolchain: arm-none-eabi-gcc (xpack 15.2.1 tested). Set ARM_GCC_BIN or pass --bin.

Usage:
    python tools/build_lookpicker.py [--bin <toolchain bin dir>] [--out <mod path>]
Expected: 68,796 bytes, sha256 e7c3de3405c857374d802653b54e500724533c940f643a586a06717cbba82394
"""
import argparse
import hashlib
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "fw202_src" / "mods" / "look_picker"
MLV2 = ROOT / "fw202_src" / "mlv2"
DEFAULT_BIN = r"G:\AI项目\2026-11-30-20-57-47\work\xpack\xpack-arm-none-eabi-gcc-15.2.1-1.1\bin"

CFLAGS = [
    "-mthumb", "-mcpu=cortex-a5", "-mfpu=vfpv3-d16", "-mfloat-abi=softfp",
    "-Os", "-ffreestanding", "-fno-builtin", "-nostdlib", "-nostartfiles",
    "-fno-stack-protector", "-fomit-frame-pointer", "-Wall", "-Wextra",
    "-Wno-unused-parameter", "-DA7C_FW_203=1", "-fpie", "-fvisibility=hidden",
]
HOOK = "0x065a1894:2de9f04184b0044602af0846:lp_event_push_trampoline"


def run(cmd):
    print("+", " ".join(str(c) for c in cmd), flush=True)
    r = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    if r.stdout:
        print(r.stdout.rstrip())
    if r.returncode != 0:
        print(r.stderr.rstrip(), file=sys.stderr)
        raise SystemExit(r.returncode)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=os.environ.get("ARM_GCC_BIN", DEFAULT_BIN))
    ap.add_argument("--out", default=str(ROOT / "out" / "LookPicker_fndbl.mod"))
    a = ap.parse_args()
    b = Path(a.bin)
    cc = b / "arm-none-eabi-gcc.exe"
    ld = b / "arm-none-eabi-ld.exe"
    out = Path(a.out)
    w = ROOT / "out" / "lp_fn_build"
    w.mkdir(parents=True, exist_ok=True)

    run([cc, *CFLAGS, "-I", SRC, "-c", SRC / "look_picker.c", "-o", w / "lp.o"])
    run([cc, *CFLAGS, "-c", SRC / "look_picker_trampoline.S", "-o", w / "t.o"])
    run([ld, "--build-id=none", "-T", MLV2 / "mod_v2.ld", w / "lp.o", w / "t.o", "-o", w / "lp.elf"])
    run([
        sys.executable, MLV2 / "pack_smod.py",
        "--elf", w / "lp.elf",
        "--name", "滤镜",
        "--on", "lp_life",
        "--off", "lp_life",
        "--bss", "49152",
        "--auto-on",
        "--data-symbol", "zvc_look_packets",
        "--hook", HOOK,
        "--reloc-layout", SRC / "reference_layout_ilce7c.txt",
        "--out", out,
    ])
    d = out.read_bytes()
    print("size=%d sha256=%s" % (len(d), hashlib.sha256(d).hexdigest()))


if __name__ == "__main__":
    main()