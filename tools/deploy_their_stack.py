#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""把 tinthien7918 的 FW 2.03 插件栈部署到 A7C（纯 RAM，只写 /tmp_bt）。

流程对齐 waisiwei17 的 beta 部署器：
  1) mkdir /tmp_bt/{mlv2,mods}
  2) 逐个上传（先写 /tmp/jiritsu，再 cp 到 /tmp_bt）
  3) chmod 700 /tmp_bt/mlv2_guard
  4) mlv2_guard check   → 只读校验
  5) mlv2_guard install → 注入 im.elf

用法：
  python tools/deploy_their_stack.py --stage files     # 只上传文件
  python tools/deploy_their_stack.py --stage check     # 只跑 check
  python tools/deploy_their_stack.py --stage install   # check + install
"""
import argparse
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "deps"))

import a7c_compat  # noqa: E402

ART = os.path.join(HERE, "..", "artifacts")          # 仓库内的正式产物
PAY = os.path.join(HERE, "..", "..", "work", "a7c203_payload")  # 兼容旧路径


def resolve_payload(name):
    """优先用仓库 artifacts/ 的产物，避免"编了新的却装旧的"。"""
    for base in (ART, PAY):
        p = os.path.join(base, name)
        if os.path.exists(p):
            return p
    return os.path.join(PAY, name)
TMP = "/tmp/jiritsu"

# (本地文件名, 相机目标路径, 是否需要 chmod 700)
FILES = [
    ("mlv2_guard_compact.elf", "/tmp_bt/mlv2_guard", True),
    ("mlv2.req",               "/tmp_bt/mlv2.req",   False),
    ("core.bin",               "/tmp_bt/mlv2/core.bin", False),
    ("MenuA7C2_auto.mod",      "/tmp_bt/mods/MenuA7C2.mod", False),
    ("MenuTouchFull_auto.mod", "/tmp_bt/mods/MenuTouchFull.mod", False),
    ("LookPicker_auto2.mod",   "/tmp_bt/mods/LookPicker.mod", False),
    # ScreenCal.mod 暂不并入：上游工程 libObj 参考基线比我们高 0x5A48，
    # 其钩子原始字节对不上（mlv2 判 invalid → Mods 页显示 err）。见 docs/屏幕校色_移植分析.md
    ("zvc_ctl.elf",            "/tmp_bt/zvc_ctl", True),
    ("zvc_repo.ko", "/tmp_bt/zvc_fl4.ko", False),
    ("mods/hires/Hires.mod",   "/tmp_bt/mods/Hires.mod", False),
    ("mods/hires/HiresHD.mod", "/tmp_bt/mods/HiresHD.mod", False),
]


def connect():
    for i in range(5):
        try:
            return a7c_compat.install(verbose=False)
        except Exception as exc:  # noqa: BLE001
            print("连接重试 %d: %s" % (i + 1, str(exc)[:90]), flush=True)
            time.sleep(3)
    raise SystemExit("无法连接相机")


def stage_mount(cam):
    rc, o = cam.sh("grep -c tmp_bt /proc/mounts", timeout=20)
    if "1" in (o or ""):
        print("/tmp_bt 已是 tmpfs", flush=True)
        return
    rc, o = cam.sh("mount -t tmpfs -o size=1024k tmpfs /tmp_bt", timeout=30)
    rc2, o2 = cam.sh("grep -F tmp_bt /proc/mounts", timeout=20)
    print("mount ->", (o2 or "").strip()[:120], flush=True)


def stage_files(cam, j):
    stage_mount(cam)
    print("mkdir ...", flush=True)
    rc, o = cam.sh("mkdir -p /tmp_bt/mlv2 /tmp_bt/mods", timeout=30)
    print("  ->", (o or "").strip()[:120])
    for local, dest, need_x in FILES:
        if local.startswith("mods/hires/"):
            src = os.path.join(os.path.dirname(HERE), local)
        elif local.startswith("../"):
            src = os.path.normpath(os.path.join(HERE, local))
        else:
            src = resolve_payload(local)
        data = open(src, "rb").read()
        tmp = TMP + "/_up_" + local
        st, _ = j.write_file(tmp, data)
        if st != 0:
            raise SystemExit("写入 %s 失败: %s" % (tmp, st))
        rc, o = cam.sh("cp %s %s" % (tmp, dest), timeout=40)
        rc, chk = cam.sh("ls -l %s" % dest, timeout=25)
        size_ok = ("%d" % len(data)) in (chk or "")
        print("  %-26s %6d B  %s" % (local, len(data), "ok" if size_ok else ("待查: " + (chk or "").strip()[:80])), flush=True)
        if need_x:
            cam.sh("chmod 700 %s" % dest, timeout=25)
    rc, o = cam.sh("ls -l /tmp_bt /tmp_bt/mods /tmp_bt/mlv2", timeout=30)
    print(((o or "").strip().replace("\n", " | "))[:700], flush=True)


def stage_check(cam):
    rc, o = cam.sh("cd /tmp_bt && ./mlv2_guard check /tmp_bt/mlv2.req", timeout=90)
    print("check 返回 %s" % rc)
    print((o or "").strip()[:800], flush=True)
    return o or ""


def stage_install(cam):
    rc, o = cam.sh("cd /tmp_bt && ./mlv2_guard install /tmp_bt/mlv2.req", timeout=120)
    print("install 返回 %s" % rc)
    print((o or "").strip()[:800], flush=True)
    return o or ""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--mod", default="en", choices=["en", "zh"],
                    help="MenuA7C2 用英文原版(en)还是中文版(zh)")
    ap.add_argument("--menu-file", default="",
                    help="直接指定 work/a7c203_payload 下的菜单产物名，例如 MenuA7C2_sfx3.mod")
    ap.add_argument("--no-zvc-load", action="store_true",
                    help="insmod 后不跑 zvc_ctl load（正式流程必须这样：catalog 交给 LookPicker 自己提交，"
                         "否则导入/载入内置会 EBUSY -16）")
    ap.add_argument("--no-menu", action="store_true",
                    help="不装我们自己的 MenuA7C2（隔离测试第三方面板被打断的情况）")
    ap.add_argument("--no-look", action="store_true",
                    help="不装 LookPicker（用于与其它抢同一钩子的 mod 做隔离测试）")
    ap.add_argument("--with-screen", default="",
                    help="按需挂载屏幕校色 mod（如 ScreenCal_ours.mod）；不给则不挂")
    ap.add_argument("--look-file", default="",
                    help="直接指定 work/a7c203_payload 下的滤镜 mod 名，例如 LookPicker_mirror.mod")
    ap.add_argument("--stage", default="files",
                    choices=["all", "mount", "files", "check", "install", "insmod"])
    args = ap.parse_args()
    if args.menu_file:
        for k, (local, dest, x) in enumerate(FILES):
            if local.startswith("MenuA7C2"):
                FILES[k] = (args.menu_file, dest, x)
                break
    if args.no_menu:
        FILES[:] = [f for f in FILES if not f[0].startswith("MenuA7C2")]
    if args.no_look:
        FILES[:] = [f for f in FILES if not f[0].startswith("LookPicker")]
    if args.with_screen:
        FILES.append((args.with_screen, "/tmp_bt/mods/ScreenCal.mod", False))
    if args.look_file:
        for k, (local, dest, x) in enumerate(FILES):
            if local.startswith("LookPicker"):
                FILES[k] = (args.look_file, dest, x)
                break
    if args.mod == "zh" and not args.menu_file:
        for k, (local, dest, x) in enumerate(FILES):
            if local == "MenuA7C2.mod":
                FILES[k] = ("MenuA7C2_zh4.mod", dest, x)
                break
    cam = connect()
    j = cam.C()
    if args.stage == "all":
        stage_files(cam, j)
        stage_check(cam)
        stage_install(cam)
    elif args.stage == "mount":
        stage_mount(cam)
    elif args.stage == "files":
        stage_files(cam, j)
    elif args.stage == "check":
        stage_check(cam)
    elif args.stage == "install":
        stage_check(cam)
        stage_install(cam)
    elif args.stage == "insmod":
        rc, o = cam.sh("insmod /tmp_bt/zvc_fl4.ko", timeout=60)
        print("insmod 返回 %s: %s" % (rc, (o or "").strip()[:200]))
        if args.no_zvc_load:
            print("zvc_ctl load 跳过（--no-zvc-load）：catalog 留给 LookPicker 自己提交")
        else:
            rc, o = cam.sh("/tmp_bt/zvc_ctl load", timeout=60)
            print("zvc_ctl load 返回 %s: %s" % (rc, (o or "").strip()[:300]))


if __name__ == "__main__":
    main()
