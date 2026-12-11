#!/usr/bin/env python3
"""sfx_ctl.py - 快门音开关 / 退场（配合 src/sfx_only.c）

用法：
  python tools/sfx_ctl.py --off        # 静音（保留实例，可再开）
  python tools/sfx_ctl.py --on         # 恢复有声
  python tools/sfx_ctl.py --stop       # 让实例退场（还原 GOT 钩子）
  python tools/sfx_ctl.py --status     # 看当前状态

原理：payload 每张快门检查 /tmp/jiritsu/sfx_off；心跳检查 /tmp/jiritsu/sfx_stop。
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, 'deps'))
import a7c_compat  # noqa: E402

OFF = '/tmp/jiritsu/sfx_off'
STOP = '/tmp/jiritsu/sfx_stop'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--on', action='store_true')
    ap.add_argument('--off', action='store_true')
    ap.add_argument('--stop', action='store_true')
    ap.add_argument('--status', action='store_true')
    a = ap.parse_args()
    cam = a7c_compat.install(verbose=False)
    if a.on:
        cam.sh('rm -f %s' % OFF, timeout=20)
        print('快门音：开（已移除 sfx_off）')
    if a.off:
        cam.sh('touch %s' % OFF, timeout=20)
        print('快门音：关（已创建 sfx_off）')
    if a.stop:
        cam.sh('touch %s' % STOP, timeout=20)
        print('已请求退场（sfx_stop），心跳命中后钩子会还原')
    if a.status or not (a.on or a.off or a.stop):
        rc, o = cam.sh('ls %s %s 2>&1' % (OFF, STOP), timeout=20)
        print((o or '').strip())
    return 0


if __name__ == '__main__':
    sys.exit(main())
