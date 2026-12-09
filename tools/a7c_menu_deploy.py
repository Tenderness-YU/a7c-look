#!/usr/bin/env python3
"""a7c_menu_deploy.py - 部署浮层菜单载荷（menu*.so），一条命令走完标准流程

流程（照 docs/05 的定稿）：
  1. 清 /tmp/jiritsu 的旧 .so/.adf/.bin/.log
  2. 推载荷 -> /tmp/jiritsu/keep_j.so   （stub 的 KEEPP 是定长 22 字符的硬编码名）
  3. 推 work/sfx/long.adf -> /tmp/jiritsu/long.adf（内置 Kasha3 短音，菜单回退用）
  4. echo 1 > probe_on
  5. stub 写进 libJit.so 触发 dlopen
  6. 轮询等菜单日志稳定，打印出来

用法：
  python tools/a7c_menu_deploy.py                      # 默认 m7c/build/menu3a.so
  python tools/a7c_menu_deploy.py --so m7c/build/menu2x.so
  python tools/a7c_menu_deploy.py --no-inject          # 只传文件
  python tools/a7c_menu_deploy.py --watch 30           # 部署后盯日志 30 秒
"""
import argparse
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
REMOTE = '/tmp/jiritsu'
LIBJIT = REMOTE + '/libJit.so'
STUB = os.path.join(ROOT, 'payloads', 'm7c_stub_k.so')
LONGADF = os.path.join(ROOT, 'payloads', 'long.adf')
MENULOG = REMOTE + '/m3mnuu.log'
STUBLOG = REMOTE + '/m3stub.log'


def rd(cam, path):
    try:
        st, d = cam.C().read_file(path)
    except Exception:
        return ''
    return d.decode('latin1', 'replace') if st == 0 else ''


_T0 = [0.0]


def lap(msg):
    """打印分段耗时，用来定位部署卡在哪一步。"""
    if not _T0[0]:
        _T0[0] = time.time()
        print('[  0.0s] %s' % msg)
        return
    print('[%5.1fs] %s' % (time.time() - _T0[0], msg))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--so', default=os.path.join(ROOT, 'payloads', 'menusfx.so'))
    ap.add_argument('--no-inject', action='store_true')
    ap.add_argument('--keep-logs', action='store_true',
                    help='清场时保留 *.log（崩溃后要取证时必须加这个）')
    ap.add_argument('--force', action='store_true',
                    help='即使检测到旧载荷映射也继续（通常没用，注册会失败）')
    ap.add_argument('--watch', type=int, default=0)
    a = ap.parse_args()

    sys.path.insert(0, HERE)
    sys.path.insert(0, os.path.join(os.path.dirname(HERE), "deps"))
    import a7c_compat
    cam = a7c_compat.install(verbose=False)

    if not os.path.exists(a.so):
        print('缺载荷：%s' % a.so)
        return 2
    blob = open(a.so, 'rb').read()
    print('[载荷] %s  %d B' % (os.path.basename(a.so), len(blob)))
    if len(blob) > 65536:   # 实测 write_file 单次可传 57KB（浮层即如此），32767 是旧假设
        print('! 超过 65536，拒绝上传')
        return 2
    adf = b''
    if os.path.exists(LONGADF):
        adf = open(LONGADF, 'rb').read()
    print('[内置音] long.adf  %d B' % len(adf))

    code, o = cam.sh('cat /proc/uptime', timeout=40)
    print('[相机] uptime = %s' % (o or '?').strip().split(' ')[0])

    # 0. 预检：旧载荷还挂在内存里时，新载荷的 AdfCh 注册必定失败（槽位被占），
    #    构造函数会在「注册失败」处直接退出 —— 等于白部署。只有断电重启能清干净。
    if not a.force:
        # 用 stub 日志里那行「jiritsu maps before dlopen = N」判断旧载荷是否还活着。
        # 以前这里是 `cat /proc/162/maps`：几百 KB 输出必然超时（90s × 重试），
        # 实测把整个部署拖到 196 秒。小文件读取只要 0.8 秒，信号完全等价。
        try:
            st, raw = cam.C().read_file(STUBLOG)
            txt = raw.decode('utf-8', 'replace') if raw else ''
        except Exception:
            txt = ''
        nold = 0
        for line in txt.splitlines():
            if 'maps before dlopen =' in line:
                try:
                    nold = int(line.split('=', 1)[1].strip())
                except Exception:
                    nold = 0
        if nold > 1:
            print('! 检测到 %d 个旧载荷映射（stub 日志记录）' % nold)
            print('  新载荷会因音频注册槽被占而失败。请先断电重启：')
            print('    关机 → 取出电池 3 秒 → 装回 → 插线')
            print('  确认干净后再跑本命令（--force 可跳过此检查，但通常无效）')
            return 2

    lap('清场')
    # 1. 清场。--no-inject / --keep-logs 时不动日志（防止删掉上一次崩溃的现场）
    if a.keep_logs or a.no_inject:
        pat = '*.so *.adf *.bin kpath'
    else:
        pat = '*.so *.adf *.bin *.log kpath'
    # 注意：**绝不能删 out.txt** —— 那就是本条命令写返回值的地方。
    # 删掉它，shell 会写到已 unlink 的 inode，我们永远读不到完成标记，
    # 结果是整整 90 秒超时（实测把部署拖到 196 秒）。df/tail 在相机上也不存在。
    cam.sh('cd %s && rm -f %s 2>/dev/null; echo 1 > probe_on; echo DONE' % (REMOTE, pat), timeout=60)

    j = cam.C()
    # 2. 载荷：远端名直接用版本文件名（menu3c.so 等），并写 kpath 让 stub 去加载它。
    #    必须换名字：glibc 的 dlopen 按路径名命中缓存，同路径第二次加载不会重跑构造函数，
    #    等于「改了代码但跑的还是旧的」——踩过一次。
    keep_remote = REMOTE + '/' + os.path.basename(a.so)
    if len(keep_remote) < 9 or len(keep_remote) > 60:
        print('! 远端路径长度不合适：%r = %d' % (keep_remote, len(keep_remote)))
        return 2
    lap('写载荷')
    st, _ = j.write_file(keep_remote, blob)
    print('[写] %s  st=0x%08x  (%d B)' % (keep_remote, st if isinstance(st, int) else 0, len(blob)))
    st, _ = j.write_file(REMOTE + '/kpath', keep_remote.encode())
    print('[写] kpath -> %s  st=0x%08x' % (keep_remote, st if isinstance(st, int) else 0))
    if adf:
        st, _ = j.write_file(REMOTE + '/long.adf', adf)
        print('[写] long.adf  st=0x%08x  (%d B)' % (st if isinstance(st, int) else 0, len(adf)))

    # 3. 开关（已在上面清理时置位）

    if a.no_inject:
        print('（--no-inject：未触发加载）')
        return 0

    lap('注入 stub')
    # 4. 注入 stub
    stub = open(STUB, 'rb').read()
    pad = int(time.time()) % 97
    payload = stub + b'\x00' * pad
    print('[注入] stub %d B -> libJit.so  pad=%d' % (len(stub), pad))
    try:
        jj = cam.C()
        jj.select(LIBJIT)
        st, _ = jj.jiritsu(16, b'\x00\xff\x00' + payload, retries=1)
        print('  status=%s' % (('0x%08x' % st) if isinstance(st, int) else st))
    except Exception as e:
        print('  回复异常 %s（通常已投递，继续）' % type(e).__name__)
        try:
            cam._hard_recover()
        except Exception:
            pass
        time.sleep(3)

    # 5. 等日志：见到完成标记立刻返回，最长等 8 轮
    def wait_log(path, label, rounds=8, marker=None):
        last, txt, still = -1, '', 0
        for _ in range(rounds):
            time.sleep(0.5)
            try:
                txt = rd(cam, path)
            except Exception:
                txt = ''
            n = len(txt)
            if marker and marker in txt:
                break                      # 已经写完了，不用再等
            still = still + 1 if (n and n == last) else 0
            if still >= 2:
                break
            last = n
        print('--- %s ---' % label)
        print(txt.strip() or '(空)')
        return txt

    lap('等 stub 日志')
    wait_log(STUBLOG, 'stub 日志', marker='keep')
    lap('等菜单日志')
    wait_log(MENULOG, '菜单日志', marker='ui r=')
    lap('完成')

    if a.watch:
        print('--- 盯日志 %d 秒（现在去按 MENU）---' % a.watch)
        last = -1
        t0 = time.time()
        while time.time() - t0 < a.watch:
            time.sleep(2)
            txt = rd(cam, MENULOG)
            if len(txt) != last:
                new = txt[last:] if last > 0 and len(txt) > last else txt
                print(new.strip())
                last = len(txt)

    print('\n[提示] 拔掉 USB 线后操作菜单；日志随时可用 --watch 0 重读')
    return 0


if __name__ == '__main__':
    sys.exit(main())
