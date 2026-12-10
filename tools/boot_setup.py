#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""开机一键恢复：部署 tinthien 的插件栈 + 打我们的超采补丁。

用法：
  python tools/boot_setup.py                 # 插件栈(中文) + 4K超采
  python tools/boot_setup.py --no-hires      # 只部署插件栈
  python tools/boot_setup.py --hd            # 改成 1080 超采（10bit 4:2:2）

做完后相机里：
  MENU → 第 7 页 Mods → 打开「新菜单」→ 三列中文菜单
  视频档 4K 30p → 超采生效
"""
import argparse
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

HIRES_4K = ["aic1", "aic2", "apl0", "imola", "mp4", "cfg0_prof", "cfg0_rate"]


def run(args, label):
    print("\n=== %s ===" % label, flush=True)
    r = subprocess.run([sys.executable] + args, cwd=HERE)
    return r.returncode


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--no-hires", action="store_true", help="不打超采补丁")
    ap.add_argument("--hd", action="store_true", help="打 1080 超采（10bit 4:2:2）")
    ap.add_argument("--mod", default="zh", choices=["zh", "en"])
    args = ap.parse_args()

    rc = run(["deploy_their_stack.py", "--stage", "all", "--mod", args.mod], "插件栈")
    if rc != 0:
        print("[boot_setup] 插件栈部署失败，继续尝试补丁", flush=True)

    if not args.no_hires:
        patches = HIRES_4K if not args.hd else HIRES_4K
        for p in patches:
            run(["cal_patch.py", "--apply", p], "超采 %s" % p)

    print("\n[boot_setup] 完成。相机：MENU → Mods → 开新菜单；视频档设 4K 30p", flush=True)


if __name__ == "__main__":
    main()
