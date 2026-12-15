#!/usr/bin/env python3
"""prepare_sd.py —— 把 artifacts/sd/ 的交付文件集写到 SD 卡（并逐件校验）。

用法（Windows；SD 卡插读卡器）：
    python tools/prepare_sd.py H:              # 只写文件 + 校验
    python tools/prepare_sd.py H: --format     # 先格 FAT32（清空卡！）再写
    python tools/prepare_sd.py H: --verify     # 只校验卡上文件是否与 artifacts/sd 一致

说明：
  * SD 必须是 FAT32（fmt_fat32.py / --format 会做；Windows GUI 不支持 >32GB FAT32）
  * 写后务必「安全弹出」，不要在写入中拔卡；相机运行中也不要拔卡（会弄脏 FAT → 开机卡死）
  * 交付集内容（18 件）：
      a7c_boot/  4 件（引导配套，bootd 从 SD 读）
      mods/      7 件（A7C II 菜单 / 遮罩选项 / 当滤镜 LookPicker / 屏幕校色 v2.2.3 / 快门音效 / 触控 MenuTouchFull_auto / SfxCore 同步内核）
      ZVC/       2 件（a7c_extra_11 原包 + ours18 我们的 18 档）
      SOUNDS/    5 件（ours_shutter.bin / SHUTTER1.BIN / bingbingbin.bin / zagou.bin / zyjh.bin）
"""
import argparse
import hashlib
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SRC = os.path.join(ROOT, "artifacts", "sd")


def sha(p):
    return hashlib.sha256(open(p, "rb").read()).hexdigest()


def walk():
    for root, _, files in os.walk(SRC):
        for f in sorted(files):
            if f == "MANIFEST.sha256":
                continue
            p = os.path.join(root, f)
            yield p, os.path.relpath(p, SRC)


def do_verify(drive):
    ok = bad = 0
    for s, rel in walk():
        d = os.path.join(drive, rel)
        if not os.path.exists(d):
            print("缺失 %-28s" % rel); bad += 1; continue
        if sha(s) == sha(d):
            ok += 1
        else:
            print("不符 %-28s" % rel); bad += 1
    print("verify: ok=%d bad=%d" % (ok, bad))
    return 0 if bad == 0 else 2


def do_copy(drive):
    ok = bad = 0
    for s, rel in walk():
        d = os.path.join(drive, rel)
        os.makedirs(os.path.dirname(d), exist_ok=True)
        shutil.copy2(s, d)
        if sha(s) == sha(d):
            ok += 1; print("wrote %-28s %8d OK" % (rel, os.path.getsize(d)))
        else:
            bad += 1; print("FAIL  %-28s" % rel)
    print("copy: ok=%d bad=%d" % (ok, bad))
    return 0 if bad == 0 else 2


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("drive", help="如 H:")
    ap.add_argument("--format", action="store_true", help="先格 FAT32（清空！）")
    ap.add_argument("--verify", action="store_true", help="只校验")
    a = ap.parse_args()
    dr = a.drive if a.drive.endswith("\\") or a.drive.endswith("/") else a.drive + os.sep
    if a.verify:
        return do_verify(dr)
    if a.format:
        r = subprocess.call([sys.executable, os.path.join(HERE, "fmt_fat32.py"), a.drive])
        if r != 0:
            print("格式化失败 rc=", r); return r
    return do_copy(dr)


if __name__ == "__main__":
    sys.exit(main())
