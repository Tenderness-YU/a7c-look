#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""开机一键恢复：插件栈 + zvc 内核 + 我们的 18 档 + 超采。

用法：
  python tools/boot_setup.py               # 全套（推荐）
  python tools/boot_setup.py --no-kernel   # 不加载 zvc 内核（滤镜不出画）
  python tools/boot_setup.py --no-hires    # 不打超采补丁

做完后相机里：
  MENU → 第 7 页 Mods → 「触控」+「新菜单」+「滤镜」
  滤镜：左侧滑呼出；SD 的 /ZVC/*.BIN 或 /A7Cmod/A7CLUT/*.BIN 可导入
"""
import argparse
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEPS = os.path.join(os.path.dirname(HERE), "deps")

HIRES_4K = ["aic1", "aic2", "apl0", "imola", "mp4", "cfg0_prof", "cfg0_rate"]


def run(args, label):
    print("\n=== %s ===" % label, flush=True)
    return subprocess.run([sys.executable] + args, cwd=HERE).returncode


def cam_sh(cmds, label):
    print("\n=== %s ===" % label, flush=True)
    code = (
        "import sys; sys.path.insert(0, %r)\n"
        "import a7c_compat\n"
        "cam = a7c_compat.install(verbose=False)\n"
        "for c in %r:\n"
        "    rc, o = cam.sh(c, timeout=60)\n"
        "    print('$ ' + c)\n"
        "    print((o or '').strip())\n"
    ) % (DEPS, cmds)
    return subprocess.run([sys.executable, "-u", "-c", code], cwd=HERE).returncode


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--mod", default="zh", choices=["zh", "en"])
    ap.add_argument("--no-kernel", action="store_true", help="不加载 zvc 内核")
    ap.add_argument("--no-hires", action="store_true", help="不打超采补丁")
    args = ap.parse_args()

    run(["deploy_their_stack.py", "--stage", "all", "--mod", args.mod], "插件栈")

    if not args.no_kernel:
        cam_sh([
            "insmod /tmp_bt/zvc_fl4.ko 2>&1; echo rc=$?",
            "grep zvc /proc/modules",
            "/tmp_bt/zvc_ctl load 2>&1",
        ], "zvc 内核 + 18 档")

    if not args.no_hires:
        for p in HIRES_4K:
            run(["cal_patch.py", "--apply", p], "超采 %s" % p)

    print("\n[boot_setup] 完成。Mods 里开「触控」「新菜单」；滤镜左侧滑呼出", flush=True)


if __name__ == "__main__":
    main()
