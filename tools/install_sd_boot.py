#!/usr/bin/env python3
"""install_sd_boot.py —— 在 A7C(FW 2.03) 机身侧安装/卸载 SD-Boot 引导壳。

做的事（与社区 v0.5.0 的 install_fw203.py 等价，但走我们已验证的 USB 通道）：
    1) 校验 /version.txt == 39119_08.2026013101
    2) 把 6 个引导件写进 /setting/a7c_boot/（权限按规格）
    3) 写 /etc/ld.so.preload = 一行 /setting/a7c_boot/a7c_preload.so
    4) 逐件回读校验

用法：
    python tools/install_sd_boot.py status
    python tools/install_sd_boot.py install  [--pkg build/refs/pkg_v050/payloads/boot_shell]
    python tools/install_sd_boot.py uninstall

依赖：tools/a7c_compat.py 能跑通（USB 连接 + jiritsu 通道；见 docs/AI安装指南.md 第 1 节）。
"""
import argparse
import hashlib
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "deps"))
sys.path.insert(0, HERE)

EXPECT_VER = "39119_08.2026013101"
BOOT_ROOT = "/setting/a7c_boot"
PRELOAD = "/etc/ld.so.preload"
PRELOAD_LINE = "/setting/a7c_boot/a7c_preload.so"
MODES = {
    "a7c_preload.so": "755",
    "a7c_bootd.elf": "755",
    "mlv2_guard": "755",
    "core.bin": "644",
    "mlv2.req": "644",
    "zvc_fl4.ko": "644",
}
DEFAULT_PKG = os.path.join(ROOT, "build", "refs", "pkg_v050", "payloads", "boot_shell")


def connect():
    import a7c_compat

    cam = a7c_compat.install(verbose=False)
    return cam


def sh(cam, cmd, t=40):
    rc, o = cam.sh(cmd, timeout=t)
    return (o or "").strip()


def rd(cam, path, tmp="/tmp/jiritsu/_isb_rd"):
    """把相机上文件拷到 /tmp/jiritsu 再读回（read_file 只认 /tmp/jiritsu 前缀）。"""
    cam.sh("cp %s %s 2>/dev/null" % (path, tmp), timeout=30)
    st, d = cam.C().read_file(tmp)
    return d


def do_status(cam):
    print("version.txt :", sh(cam, "cat /version.txt"))
    print("bootdir     :", sh(cam, "ls %s 2>&1" % BOOT_ROOT).replace("\n", " | "))
    print("preload     :", sh(cam, "cat %s 2>&1" % PRELOAD))
    print("zvc modules :", sh(cam, "grep -c '^zvc' /proc/modules"))


def do_install(cam, pkg):
    ver = sh(cam, "cat /version.txt")
    if ver != EXPECT_VER:
        print("!! 固件版本不符：%s（要求 %s）——停止" % (ver, EXPECT_VER))
        return 2
    names = list(MODES)
    if not all(os.path.exists(os.path.join(pkg, n)) for n in names):
        print("!! 包目录缺文件：", pkg)
        return 2
    old = sh(cam, "ls %s 2>&1" % BOOT_ROOT)
    print("before:", old.replace("\n", " | "))
    print("mkdir :", sh(cam, "mkdir -p %s && echo ok" % BOOT_ROOT))
    recs = []
    for n in names:
        data = open(os.path.join(pkg, n), "rb").read()
        want = hashlib.sha256(data).hexdigest()
        cam.C().write_file("/tmp/jiritsu/_isb_" + n, data)
        sh(cam, "cp /tmp/jiritsu/_isb_%s %s/%s && chmod %s %s/%s && rm -f /tmp/jiritsu/_isb_%s"
           % (n, BOOT_ROOT, n, MODES[n], BOOT_ROOT, n, n))
        got = rd(cam, "%s/%s" % (BOOT_ROOT, n))
        ok = hashlib.sha256(got).hexdigest() == want
        recs.append({"name": n, "size": len(data), "sha256": want, "readback": "OK" if ok else "MISMATCH"})
        print("  %-16s %6d %s %s" % (n, len(data), want[:12], "OK" if ok else "★回读不符(%d B)" % len(got)))
    if not all(r["readback"] == "OK" for r in recs):
        print("!! 有文件回读不符，不激活 preload；请重试或用 uninstall 清理")
        return 3
    cam.C().write_file("/tmp/jiritsu/_isb_pl", (PRELOAD_LINE + "\n").encode())
    sh(cam, "cp /tmp/jiritsu/_isb_pl %s && chmod 644 %s" % (PRELOAD, PRELOAD))
    got = rd(cam, PRELOAD).decode(errors="replace").strip()
    print("preload:", repr(got), "OK" if got == PRELOAD_LINE else "★不符")
    # 清掉可能存在的三振 guard（否则 bootd 不再重试）
    sh(cam, "rm -f %s/boot.guard %s/disable" % (BOOT_ROOT, BOOT_ROOT))
    print("done: 装好了。请按 docs/AI安装指南.md 第 4 节做冷启动（取电池 30 秒 + SD 卡必须在机内）")
    return 0


def do_uninstall(cam):
    print("1) 备份并清空 preload")
    sh(cam, "cp %s /tmp/jiritsu/ld.so.preload.bak 2>/dev/null; : > %s; echo done" % (PRELOAD, PRELOAD))
    print("2) 备份并移除 /setting/a7c_boot")
    print("  ", sh(cam, "cp -r %s /tmp/jiritsu/a7c_boot.bak 2>/dev/null; rm -rf %s; echo done" % (BOOT_ROOT, BOOT_ROOT)))
    print("3) 复核:", sh(cam, "ls %s 2>&1" % BOOT_ROOT), "| preload:", repr(sh(cam, "cat %s 2>&1" % PRELOAD)))
    print("回原厂了。取电池 30 秒重启。")
    return 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("action", choices=["status", "install", "uninstall"])
    ap.add_argument("--pkg", default=DEFAULT_PKG)
    a = ap.parse_args()
    cam = connect()
    if a.action == "status":
        do_status(cam)
        return 0
    if a.action == "install":
        return do_install(cam, a.pkg)
    return do_uninstall(cam)


if __name__ == "__main__":
    sys.exit(main())
