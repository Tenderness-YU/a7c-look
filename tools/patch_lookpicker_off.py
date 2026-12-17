#!/usr/bin/env python3
"""Fix LookPicker.mod SMOD header so the OFF entry points at lp_life.

Why: LookPicker 66,884+ (persist versions) are ACTION mods whose `on` entry is
lp_life (0x6041). `lp_life(int on)` starts with `if (!on) ...` which tears down
the overlay/ticker and restores the original filter slot. The 12-16 build was
packed without `--off lp_life`, leaving header off=0. loader toggle() skips the
off callback when off==0 (it only reverts hooks and marks the mod disabled), so
switching the menu item to OFF froze the camera: lp_life(0) never ran.

Fix: copy `on` into the `off` field (file offset 0x3C) when off == 0.
Only 4 header bytes change; code/cks are untouched (smod.validate_payload passes).

Usage:
    python tools/patch_lookpicker_off.py IN.mod OUT.mod
"""
import hashlib
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "build", "fw203adapter"))
import smod  # noqa: E402

OFF_FIELD_OFFSET = 0x3C


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    src, dst = sys.argv[1], sys.argv[2]
    d = bytearray(open(src, "rb").read())
    magic, ver, flags, name, size, cks, bss, on, off, nh = struct.unpack_from(
        "<III32s6I", d, 0
    )
    print("before: len=%d on=%#x off=%#x sha256=%s" % (len(d), on, off, hashlib.sha256(d).hexdigest()))
    if off == 0:
        if not (on & 1):
            print("on entry %#x is not a thumb address" % on)
            return 1
        struct.pack_into("<I", d, OFF_FIELD_OFFSET, on)
    elif off != on:
        print("off=%#x is neither 0 nor on; refusing to guess" % off)
        return 1
    r = smod.validate_payload(dst, bytes(d))
    print("after : on=%#x off=%#x sha256=%s len=%d" % (
        r["on_offset"], r["off_offset"], hashlib.sha256(d).hexdigest(), len(d)))
    print("name=%r flags=%#x hooks=%d bss=%d" % (
        r["name"], r["flags"], len(r["hooks"]), r["bss_size"]))
    open(dst, "wb").write(d)
    print("written", dst)
    return 0


if __name__ == "__main__":
    sys.exit(main())