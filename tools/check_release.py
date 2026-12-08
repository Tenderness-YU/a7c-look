#!/usr/bin/env python3
"""check_release.py —— 发布前自检：仓库里的 payload 必须与最新构建一致

背景（2026-12-09 的事故）：
    改完 src 只重新编译、没有 `cp build/x.so payloads/x.so`，
    仓库里留着旧二进制 → 测试者装到的还是旧版，表现为「改了代码但功能没变」。
    这类问题在机上看不出来，必须靠机械检查拦住。

检查项：
    1. payloads/*.so 与 build/*.so 的 md5 必须一致
    2. payload 体积必须 < 32767（相机路径式写上限）
    3. .so 上传前需要补零到 512 倍数（注入脚本会自动做，这里只提示）
    4. 源码比 payload 新（mtime）时给出警告

用法：
    python tools/check_release.py          # 只检查
    python tools/check_release.py --fix    # 不一致就自动从 build 同步
"""
import argparse
import hashlib
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PAYLOADS = os.path.join(ROOT, 'payloads')
BUILD = os.path.join(ROOT, 'build')

# (payload 文件名, build 文件名, 依赖源文件列表)
PAIRS = [
    ('menusfx.so', 'menusfx.so', ['menusfx.c']),
    ('look.so',    'look.so',    ['look203.c', 'look_menu203.c']),
    ('lut_load', 'lut_load', ['lut_load.c']),
    ('m7c_stub_k.so', None, []),    # 预编译产物，没有构建步骤
]

# 只有走「整段路径式写」的载荷才受这个上限约束；
# look.so 由注入脚本分块上传，不受限（历史上 57KB 一直正常）。
MAX_UPLOAD = {'menusfx.so': 32767, 'lut_load': 32767}


def md5(path):
    h = hashlib.md5()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 16), b''):
            h.update(chunk)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--fix', action='store_true', help='不一致时自动从 build 同步')
    args = ap.parse_args()

    bad = 0
    print('== 发布前自检 ==')
    for pay, bld, _srcs in PAIRS:
        p = os.path.join(PAYLOADS, pay)
        if not os.path.exists(p):
            print('  [缺失] payloads/%s 不存在' % pay)
            bad += 1
            continue
        psz = os.path.getsize(p)
        pm = md5(p)
        line = '  payloads/%-14s %6d B  md5 %s' % (pay, psz, pm[:12])

        if bld:
            b = os.path.join(BUILD, bld)
            if os.path.exists(b):
                bsz = os.path.getsize(b)
                bm = md5(b)
                if bm != pm:
                    line += '  ✗ 与 build 不一致（build %d B md5 %s）' % (bsz, bm[:12])
                    if args.fix:
                        shutil.copy2(b, p)
                        line += '  → 已同步'
                        psz = bsz
                    else:
                        bad += 1
                else:
                    line += '  ✓ 与 build 一致'
            else:
                line += '  （build 产物不存在，跳过比对）'
        print(line)

        lim = MAX_UPLOAD.get(pay)
        if lim and psz >= lim:
            print('        ✗ 超过路径式写上限 %d' % lim)
            bad += 1

    # 源码比 payload 新 → 可能忘了重编
    for pay, bld, srcs_n in PAIRS:
        if not bld:
            continue
        p = os.path.join(PAYLOADS, pay)
        srcs = [os.path.join(ROOT, 'src', f) for f in srcs_n
                if os.path.exists(os.path.join(ROOT, 'src', f))]
        if not os.path.exists(p):
            continue
        newest = max((os.path.getmtime(s) for s in srcs), default=0)
        if newest > os.path.getmtime(p) + 1:
            print('  [警告] src/ 比 payloads/%s 新 —— 是不是忘了重新编译并同步？' % pay)

    print('== %s ==' % ('通过' if bad == 0 else '有 %d 项不通过' % bad))
    return 0 if bad == 0 else 1


if __name__ == '__main__':
    sys.exit(main())
