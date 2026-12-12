#!/usr/bin/env python3
"""在相机某个进程的指定映射区间里搜「33 点单调 LUT 斜坡」。

安全约束（2026-12-12 事故教训）：
  只读 /proc/<pid>/maps 里真实存在的映射区间，绝不读未映射/设备区。
用法：
  python tools/scan_proc_mem.py --pid 162 --lo 0x0771E000 --hi 0x07812000 [--chunk 65536]
"""
import argparse
import sys
import struct

sys.path.insert(0, "deps")
sys.path.insert(0, "tools")
import a7c_compat  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pid", default="162")
    ap.add_argument("--lo", required=True)
    ap.add_argument("--hi", required=True)
    ap.add_argument("--chunk", type=int, default=65536)
    ap.add_argument("--step-min", type=int, default=32)
    ap.add_argument("--step-max", type=int, default=96)
    args = ap.parse_args()

    lo, hi, chunk = int(args.lo, 16), int(args.hi, 16), args.chunk
    cam = a7c_compat.install(verbose=False)
    j = cam.C()
    hits = 0
    total = 0
    for pa in range(lo, hi, chunk):
        n = min(chunk, hi - pa)
        cmd = ("dd if=/proc/%s/mem of=/tmp/jiritsu/chunk.bin bs=4096 skip=%d count=%d 2>/dev/null"
               % (args.pid, pa // 4096, (n + 4095) // 4096))
        cam.sh(cmd, timeout=40)
        st, d = j.read_file("/tmp/jiritsu/chunk.bin")
        if st != 0 or not d:
            continue
        total += len(d)
        for i in range(0, len(d) - 66, 2):
            v = struct.unpack_from("<33H", d, i)
            if not (v[0] <= 64 and v[32] >= 1500):
                continue
            ok = True
            step = v[1] - v[0]
            if not (args.step_min <= step <= args.step_max):
                continue
            for k in range(1, 33):
                dd = v[k] - v[k - 1]
                if dd < step - 3 or dd > step + 3 or v[k] > 3000:
                    ok = False
                    break
            if ok:
                print("HIT 0x%08x v0=%d step=%d last=%d" % (pa + i, v[0], step, v[32]))
                hits += 1
    print("扫了 %d 字节，命中 %d 处" % (total, hits))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
