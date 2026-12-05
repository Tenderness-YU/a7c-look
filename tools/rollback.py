#!/usr/bin/env python3
"""rollback.py - 让浮层退场

所有改动都在内存里，所以「卸载」只有两件事：
  1. 写 /tmp/jiritsu/look_stop，让浮层自己退场（几百毫秒内生效）
  2. 想彻底回到原厂状态就断电重启 —— 内核模块和注入的库全部消失

内核模块 zvc_fl4 是 [permanent] 的，不能 rmmod，所以滤镜部分只能靠重启恢复。

用法：
  python tools/rollback.py            # 只让浮层退场
  python tools/rollback.py --hard     # 同时提示如何彻底恢复
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "deps"))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--hard", action="store_true", help="额外提示彻底恢复的方法")
    args = ap.parse_args()

    try:
        import a7c_compat
        cam = a7c_compat.install(verbose=False)
    except Exception as exc:  # noqa: BLE001
        print("连接失败：%s" % str(exc)[:100])
        return 1

    j = cam.C()
    st, _ = j.write_file("/tmp/jiritsu/look_stop", b"1")
    print("写入 look_stop：%s" % ("成功" if st == 0 else "失败 st=%s" % st))
    print("浮层会在几百毫秒内退场，菜单恢复原样。")

    if args.hard:
        print("\n彻底恢复原厂（包括内核模块）：")
        print("  1. 把电池取出来，等 10 秒再装回 —— 这是唯一能卸载 zvc_fl4 的方式")
        print("  2. 重启后不要再运行 install.py，相机就是原始状态")
        print("\n注意：软关机不算断电，内核还在跑，模块不会卸载。")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
