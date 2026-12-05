#!/usr/bin/env python3
"""verify.py - 检查当前部署状态

输出每一项的 ✅ / ❌，用来判断装到哪一步、哪一步失败。

用法：
  python tools/verify.py
  python tools/verify.py --fw-only     只检查固件版本（不连相机）
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "deps"))


def ok(flag, label, detail=""):
    print("  %s %-28s %s" % ("✅" if flag else "❌", label, detail))
    return flag


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--fw-only", action="store_true")
    args = ap.parse_args()

    print("=== 本地文件 ===")
    all_ok = True
    for p in ("payloads/look.so", "payloads/menusfx.so", "payloads/lut_load",
              "payloads/m7c_stub_k.so", "payloads/payload_kit.bin",
              "payloads/hook203.bin", "payloads/long.adf",
              "kmod/zvc_fl4_203.ko", "luts/builtin18.bin"):
        fp = os.path.join(ROOT, p)
        all_ok &= ok(os.path.exists(fp), p,
                     "%d B" % os.path.getsize(fp) if os.path.exists(fp) else "缺失")

    if args.fw_only:
        return 0 if all_ok else 1

    print("\n=== 相机 ===")
    try:
        import a7c_compat
        cam = a7c_compat.install(verbose=False)
    except SystemExit as exc:
        ok(False, "USB 连接", str(exc)[:60])
        return 1
    except Exception as exc:  # noqa: BLE001
        ok(False, "USB 连接", str(exc)[:60])
        return 1

    ok(True, "USB 连接", "已连上")

    rc, out = cam.sh("cat /proc/version", timeout=25)
    ver = (out or "").strip()
    ok("3.0.27_nl-rt106+" in ver, "内核版本", ver[:60] if ver else "读取失败")

    rc, out = cam.sh("grep zvc /proc/modules", timeout=25)
    ok(bool((out or "").strip()), "zvc_fl4 模块", (out or "").strip()[:60])

    rc, out = cam.sh("cat /setting/zvc/a7c_digest", timeout=25)
    ok(bool((out or "").strip()), "LUT digest", (out or "").strip()[:20])

    rc, out = cam.sh("ls /tmp/a7c-look-ui*.so 2>/dev/null", timeout=25)
    ui = [x for x in (out or "").split() if x.endswith(".so")]
    # vfat 不记时间戳，ls -t 会退化成名字排序，所以按版本号数字取最大
    def ver_of(p):
        try:
            return int(p.rsplit("ui", 1)[1].split(".so")[0])
        except Exception:  # noqa: BLE001
            return -1
    newest = max(ui, key=ver_of) if ui else ""
    ok(bool(ui), "浮层库", "%s（共 %d 个）" % (newest, len(ui)) if ui else "未注入")

    rc, out = cam.sh("ls /tmp/jiritsu/look_stop 2>/dev/null", timeout=25)
    ok(not (out or "").strip(), "浮层状态",
       "已请求退场（重新注入即可）" if (out or "").strip() else "在运行")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
