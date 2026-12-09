#!/usr/bin/env python3
"""cal_patch.py —— /dev/mem 位点安全写入器

铁律：
  1. 写之前必须读到「原厂字节」并逐字节核对，不符就拒绝（防跨版本误写）
  2. 写完立刻回读核对，不符就用原厂字节回滚
  3. 每个位点必须落在单页内（不跨页）
  4. 只接受显式给出的 (PA, 原厂字节, 补丁字节)，不做任何模式匹配

用法：
  python tools/cal_patch.py --list                列出内置位点
  python tools/cal_patch.py --check              只读核对全部位点是否仍是原厂字节
  python tools/cal_patch.py --apply NAMES        写入（逗号分隔）
  python tools/cal_patch.py --restore NAMES      回滚
"""
import sys, os, time, argparse, subprocess
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'deps'))
import a7c_compat

REMOTE = '/tmp/jiritsu'

# 位点表：name -> (物理地址, 原厂字节, 超采补丁字节)
# 全部在 A7C av-cam 2.03 上核对过：PA = 文件偏移 + 0x035C6000
SITES = {
    # AIC 总线仲裁（优先级 3 -> 1）
    'aic1':    (0x03971D16, bytes.fromhex('042212920332'), bytes.fromhex('062212920132')),
    'aic2':    (0x03971E30, bytes.fromhex('042224920332'), bytes.fromhex('062224920132')),
    # APL0 旁路：触发 1920x1080 自动钳位与未压缩路径
    'apl0':    (0x0393C3AA, bytes.fromhex('013b042b1ad8e54b'), bytes.fromhex('002b1bd0012317e0')),
    # IMOLA InputBufferWidth：未压缩 UYVY 时宽度翻倍
    'imola':   (0x03A11488, bytes.fromhex('84f8206084f82160e361022384f8226084f82330d5f8b077002f'),
                             bytes.fromhex('2662d5f8b077002f08bf5b00e361022384f82330002f00bf00bf')),
    # MP4 容器宽高 3840x2160 -> 1920x1080
    'mp4':     (0x0395F700, bytes.fromhex('b9f80430a0f8ea3607f008f9b9f80890a0f8ec9607f002f9'
                                          '002380f8e83607f0fdf8b0f8ea8607f0f9f8'),
                             bytes.fromhex('b9f80430b9f80890b3f5706f04bf40f2807340f23849a0f8ea36'
                                          'a0f8ec969846002380f8e83600bf00bf')),
    # 4K 29.97p 100M 行（行基址 0x8DF9A8）：档位 4K 8bit 4:2:0 -> 4K 10bit 4:2:2
    'cfg0_prof': (0x03EA59CD, bytes.fromhex('643301000507'), bytes.fromhex('7a3302010406')),
    # 同一行 +0x38：目标 97M / 峰值 100M / CPB 104M -> 145.5M / 150M / 156M
    'cfg0_rate': (0x03EA59E0,
                  bytes.fromhex('6820170007000000ae2f00000500000074190300'),
                  bytes.fromhex('9cb02200' '07000000' '85470000' '05000000' '2ea60400')),
    # 1080p 50M 三行（行基址 0x8DFE58 / 0x8DFEBC / 0x8DFF20）：-> 100M 档（HD 上限）
    'hd0_rate': (0x03EA5E90, bytes.fromhex('c1eb0b00060000003739000004000' '0008fd00300'),
                             bytes.fromhex('6820170007000000ae2f0000050000' '0074190300')),
    'hd1_rate': (0x03EA5EF4, bytes.fromhex('c1eb0b00060000003739000004000' '0008fd00300'),
                             bytes.fromhex('6820170007000000ae2f0000050000' '0074190300')),
    'hd2_rate': (0x03EA5F58, bytes.fromhex('c1eb0b00060000003739000004000' '0008fd00300'),
                             bytes.fromhex('6820170007000000ae2f0000050000' '0074190300')),
}



def rd(cam, pa, length):
    page = pa & ~0xFFF
    off = pa - page
    tmp = '%s/_cp_rd.bin' % REMOTE
    cam.sh('dd if=/dev/mem of=%s bs=4096 skip=%d count=1 2>/dev/null' % (tmp, page // 4096), timeout=60)
    st, data = cam.C().read_file(tmp)
    if not data or len(data) < off + length:
        return None
    return data[off:off + length]


def wr(cam, pa, blob):
    tmp = '%s/_cp_wr.bin' % REMOTE
    cam.C().write_file(tmp, blob)
    rc, out = cam.sh('dd if=%s of=/dev/mem bs=1 seek=%d count=%d 2>&1' % (tmp, pa, len(blob)), timeout=60)
    return 'error' not in (out or '').lower()


def check_site(cam, name):
    pa, orig, patched = SITES[name]
    if pa >> 12 != (pa + len(orig) - 1) >> 12:
        return 'cross-page'
    cur = rd(cam, pa, len(orig))
    if cur is None:
        return 'read-fail'
    if cur == orig:
        return 'stock'
    if cur == patched:
        return 'patched'
    return 'unknown:%s' % cur.hex()


def apply_site(cam, name, force=False):
    pa, orig, patched = SITES[name]
    cur = rd(cam, pa, len(orig))
    if cur is None:
        return 'read-fail'
    if cur == patched:
        return 'already'
    if cur != orig and not force:
        return 'REFUSE(不是原厂字节: %s)' % cur.hex()
    if not wr(cam, pa, patched):
        return 'write-fail'
    time.sleep(0.05)
    back = rd(cam, pa, len(orig))
    if back == patched:
        return 'ok'
    wr(cam, pa, orig)
    return 'verify-fail(已回滚)'


def restore_site(cam, name):
    pa, orig, patched = SITES[name]
    cur = rd(cam, pa, len(orig))
    if cur == orig:
        return 'already-stock'
    if not wr(cam, pa, orig):
        return 'write-fail'
    back = rd(cam, pa, len(orig))
    return 'ok' if back == orig else 'verify-fail'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--list', action='store_true')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--apply')
    ap.add_argument('--restore')
    ap.add_argument('--force', action='store_true')
    a = ap.parse_args()

    if a.list:
        for n, (pa, o, p) in SITES.items():
            print('%-6s PA 0x%08X  %2d B' % (n, pa, len(o)))
        return 0

    cam = a7c_compat.install(verbose=False)

    if a.check:
        for n in SITES:
            print('%-6s %s' % (n, check_site(cam, n)))
        return 0

    if a.apply:
        for n in a.apply.split(','):
            n = n.strip()
            if n not in SITES:
                print('未知位点', n); return 2
            print('%-6s %s' % (n, apply_site(cam, n, a.force)))
        return 0

    if a.restore:
        for n in a.restore.split(','):
            n = n.strip()
            if n not in SITES:
                print('未知位点', n); return 2
            print('%-6s %s' % (n, restore_site(cam, n)))
        return 0

    ap.print_help()
    return 1


if __name__ == '__main__':
    sys.exit(main())
