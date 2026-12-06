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

    # ---- 「过一会就打不开」的两大原因，单独查 ----
    # 1) libJit.so 里的桩被换回原厂（原厂 440 B）。菜单模块靠这个桩在 dlopen 时拉起来，
    #    桩没了 = 长按 MENU 没反应。插 USB 用工具、固件自身重置都会把它换回去。
    rc, out = cam.sh("ls -l /tmp/jiritsu/libJit.so 2>/dev/null", timeout=25)
    stub_size = 0
    for ln in (out or "").splitlines():
        f = ln.split()
        if len(f) >= 5 and f[0].startswith("-"):
            try:
                stub_size = int(f[4])
            except ValueError:
                stub_size = 0
    ok(stub_size > 1024, "libJit 桩",
       ("%d B" % stub_size) if stub_size > 1024
       else ("已被换回原厂（%d B）→ 长按 MENU 不会出菜单" % stub_size))

    # 2) 菜单模块是否真的映射进 im.elf
    rc, out = cam.sh("pidof im.elf", timeout=25)
    pid = (out or "").strip().split(" ")[0] if (out or "").strip() else ""
    n_map = 0
    if pid:
        rc, out = cam.sh("grep -c menusfx /proc/%s/maps 2>/dev/null" % pid, timeout=45)
        t = (out or "").strip()
        n_map = int(t) if t.isdigit() else 0
    ok(n_map > 0, "菜单模块映射", ("%d 段" % n_map) if n_map else "未映射（菜单不会加载）")

    if not (stub_size > 1024 and n_map > 0):
        print("\n  修复：python tools/install.py        # 三步重装")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
