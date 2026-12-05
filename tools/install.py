#!/usr/bin/env python3
"""install.py - 一键部署 A7C LOOK（音效菜单 + 滤镜 + 快门声）

三步，按顺序：
  1. menu     部署音效菜单（含「LOOK滤镜」入口，同时接管快门声）
  2. lut      加载内核模块并把 18 档滤镜灌进去
  3. overlay  注入 LOOK 浮层

任何一步失败都会停下，已完成的部分保留，可以只重跑失败那一步。

用法：
  python tools/install.py                 # 全部三步
  python tools/install.py --step menu     # 只做第一步
  python tools/install.py --ver 201       # 指定浮层版本号（远端文件名用）

前置条件：相机用 USB 连上，MSC 模式，固件 2.03。
"""
import argparse
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PY = sys.executable

STEPS = ("menu", "lut", "overlay")


def run(script, *args, retries=2, delay=6):
    """跑一个步骤。USB 栈偶发挂死（0x0D29）时自动重试。"""
    cmd = [PY, os.path.join(HERE, script)] + [str(a) for a in args]
    print("\n>>> " + " ".join(cmd), flush=True)
    for attempt in range(retries + 1):
        rc = subprocess.call(cmd)
        if rc == 0:
            return 0
        if attempt < retries:
            print("\n  失败（rc=%d），%d 秒后重试 %d/%d ..."
                  % (rc, delay, attempt + 1, retries), flush=True)
            time.sleep(delay)
    raise SystemExit(
        "\n步骤失败（rc=%d）：%s\n"
        "如果提示「USB 模式不对 0x0D29」，拔插一次 USB 线再单独重跑：\n"
        "  python tools/install.py --step %s"
        % (rc, script, script.replace("a7c_", "").replace(".py", "").replace("look_inject", "overlay").replace("lut_apply", "lut").replace("menu_deploy", "menu")))


def check_deps():
    missing = []
    for mod in ("usb", "libusb_package"):
        try:
            __import__(mod)
        except ImportError:
            missing.append(mod)
    if missing:
        print("缺少 Python 依赖：%s" % ", ".join(missing))
        print("请先运行： pip install pyusb libusb-package")
        raise SystemExit(1)


def check_payloads():
    need = [
        "payloads/look.so", "payloads/menusfx.so", "payloads/lut_load",
        "payloads/m7c_stub_k.so", "payloads/payload_kit.bin",
        "payloads/hook203.bin", "payloads/long.adf",
        "kmod/zvc_fl4_203.ko", "luts/builtin18.bin",
    ]
    missing = [p for p in need if not os.path.exists(os.path.join(ROOT, p))]
    if missing:
        print("仓库不完整，缺少：")
        for p in missing:
            print("  " + p)
        raise SystemExit(1)


def main():
    ap = argparse.ArgumentParser(description="A7C LOOK 一键部署")
    ap.add_argument("--step", choices=STEPS + ("all",), default="all")
    ap.add_argument("--ver", type=int, default=200,
                    help="浮层版本号，决定相机上 /tmp/a7c-look-ui<N>.so 的文件名")
    ap.add_argument("--lut", default=os.path.join(ROOT, "luts", "builtin18.bin"))
    ap.add_argument("--pick", type=int, default=0, help="灌完切到第几档（0 起）")
    args = ap.parse_args()

    check_deps()
    check_payloads()

    steps = STEPS if args.step == "all" else (args.step,)
    print("将执行：%s" % ", ".join(steps))

    for idx, s in enumerate(steps):
        if idx:
            time.sleep(4)          # 上一步刚写完，给 USB 栈一点时间
        if s == "menu":
            run("a7c_menu_deploy.py")
        elif s == "lut":
            run("a7c_lut_apply.py", "--bundle", args.lut, "--pick", args.pick)
        elif s == "overlay":
            run("a7c_look_inject.py", "--ver", args.ver, "--allow-lut")

    print("\n=== 完成 ===")
    print("长按 MENU 约 1 秒 → 音效菜单 → 第 2 行「LOOK滤镜」")
    print("浮层里：滤镜页切档，微调页调六项，导入页刷新 SD 卡")


if __name__ == "__main__":
    main()
