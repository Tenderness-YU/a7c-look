#!/usr/bin/env python3
"""a7c_bss_grab.py - 抓一张 viewUnified2 的 .bss 快照（给"页面差分"用）

和 a7c_pull.py 的区别：不拉磁盘文件，而是从 **运行中的 im.elf** 的
`/proc/<pid>/mem` 里切 .bss，所以拿到的是「此刻 UI 的真实状态」。

## 为什么要按 maps 算基址

`.bss` 的地址随每次开机变化（viewUnified2.so 的加载基址由 ASLR 决定）。
本工具的流程是：读 `/proc/pid/maps` → 取 viewUnified2.so 的最小映射起点当
基址 → 用 **模块内偏移**（spec 里那些 0xd0xxxx）算出绝对地址。这样即使
相机重启过也不会抓错地方；同时把基址打印出来，方便和历史快照对齐。

## 用法

    python tools/a7c_bss_grab.py --tag p1            # 整段 .bss（约 633KB，30s 内）
    python tools/a7c_bss_grab.py --tag p1 --mgr      # 只抓 MGR 实例附近 8KB（10s 内）
    python tools/a7c_bss_grab.py --tag p1 --range 0xd01400:0xd11400

产物：dump/bss_<tag>.bin（首尾各补一段，方便直接和旧快照逐字比）

安全：全程只读。唯一会写的是 /tmp/jiritsu/g.bin（临时切片），抓完删掉。
不碰 libJit.so，不注入，不改任何内存。
"""
import argparse
import json
import os
import re
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DUMP = os.path.join(ROOT, 'dump')
REMOTE = '/tmp/jiritsu'
CHUNK = 24576                     # GET_FILE2 实测上限，别调大
PAGES_PER_CHUNK = CHUNK // 4096   # 6 页一片
BATCH = 48                        # 每批片数（48*24KB ≈ 1.2MB，/tmp 只有 12.5MB）
PAGE = 4096

# viewUnified2.so 模块内偏移（spec/a7c_facts.json 实测值）
BSS_LO = 0x00d01448
BSS_OFF = (BSS_LO, 0x00d9f98c)
MGR_INST_OFF = 0x00d01450
PAGE_IDX_OFF = 0x00d0e908     # 当前页序号（1=tab1，8=设置页；A/B/A 实测可复现）


def find_pid(cam):
    code, o = cam.sh('grep -la im.elf /proc/*/cmdline', timeout=60)
    pids = re.findall(r'/proc/(\d+)/cmdline', o or '')
    return pids[0] if pids else None


def read_maps(cam, pid, name='viewUnified2.so'):
    """只取目标库的映射行。

    整份 maps 有 48KB，超过 jiritsu 单次读取上限（24576），直接 `cat` 会被截断
    —— 上次就是这样"maps 里没有 viewUnified2.so"。所以让相机侧先 grep。
    """
    code, o = cam.sh('grep -F %s /proc/%s/maps' % (name, pid), timeout=90)
    if code != 0 or not o:
        return []
    out = []
    for ln in o.splitlines():
        m = re.match(r'([0-9a-f]+)-([0-9a-f]+)\s+(\S{4})\s+([0-9a-f]+)\s+\S+\s+\d+\s*(.*)$', ln)
        if m:
            out.append((int(m.group(1), 16), int(m.group(2), 16), m.group(3),
                        int(m.group(4), 16), m.group(5).strip()))
    return out


def module_base(maps, name='viewUnified2.so'):
    segs = [s for s in maps if s[4].endswith(name)]
    if not segs:
        return None, []
    # 基址 = 偏移 0 的段的起点
    zero = [s for s in segs if s[3] == 0]
    base = min(s[0] for s in zero) if zero else min(s[0] for s in segs)
    return base, segs


def fetch(cam, pid, addr, length):
    """按页从 /proc/<pid>/mem 切片，逐片读回。

    两个约束决定了这个写法：
      * GET_FILE2 单次 ≤ 24576 字节 → 一片最多 6 页（6*4096 = 24576）；
      * /tmp 只有 12.5MB → 不能先 dd 出一整段再切，必须**边切边读边删**，
        每批 48 片（约 1.2MB）就回传一次。
    """
    a0 = addr & ~(PAGE - 1)
    lead = addr - a0
    npages = (lead + length + PAGE - 1) // PAGE
    nchunk = (npages + PAGES_PER_CHUNK - 1) // PAGES_PER_CHUNK
    print('  %d 页 → %d 片（每批 %d 片）' % (npages, nchunk, BATCH))

    j = cam.C()
    buf = bytearray()
    t0 = time.time()
    for b0 in range(0, nchunk, BATCH):
        cnt = min(BATCH, nchunk - b0)
        skip0 = a0 // PAGE + b0 * PAGES_PER_CHUNK
        script = (
            'i=0\n'
            'while [ $i -lt %d ]; do\n'
            '  n=$((%d - i*%d))\n'
            '  [ $n -gt %d ] && n=%d\n'
            '  dd if=/proc/%s/mem of=%s/p$i.bin bs=%d skip=$((i*%d+%d)) count=$n 2>/dev/null\n'
            '  i=$((i+1))\n'
            'done\n'
            'echo part-ok\n'
            % (cnt, npages - b0 * PAGES_PER_CHUNK, PAGES_PER_CHUNK,
               PAGES_PER_CHUNK, PAGES_PER_CHUNK,
               pid, REMOTE, PAGE, PAGES_PER_CHUNK, skip0)
        )
        code, o = cam.sh(script, timeout=300)
        if 'part-ok' not in (o or ''):
            print('  ! 切片失败 %s' % (o or '')[-200:])
            cam.sh('rm -f %s/p*.bin' % REMOTE, timeout=60)
            return None
        for i in range(cnt):
            st, data = j.read_file('%s/p%d.bin' % (REMOTE, i))
            if st != 0:
                print('  ! 第 %d 片读取失败 st=0x%08x' % (b0 + i, st))
                cam.sh('rm -f %s/p*.bin' % REMOTE, timeout=60)
                return None
            buf += data
        cam.sh('rm -f %s/p*.bin' % REMOTE, timeout=60)
        print('    %5.1f%%  %d/%d 字节  %.0fs'
              % (100.0 * min(len(buf), lead + length) / (lead + length),
                 min(len(buf), lead + length), lead + length, time.time() - t0),
              end='\r', flush=True)
    print()
    raw = bytes(buf)
    if len(raw) < lead + length:
        print('  ! 长度不足：%d < %d（区间里有洞，读到哪算哪）' % (len(raw), lead + length))
    seg = raw[lead:lead + length]
    print('  取到 %d 字节  %.1fs' % (len(seg), time.time() - t0))
    return seg


def summary(seg, start_off, base):
    """打印几个关键判据：MGR 实例 vptr、表格首几条 id、非零率"""
    nz = sum(1 for i in range(0, len(seg) - 3, 4) if seg[i:i + 4] != b'\0\0\0\0')
    words = len(seg) // 4
    print('  非零字 %d/%d (%.1f%%)' % (nz, words, 100.0 * nz / max(1, words)))
    i = MGR_INST_OFF - start_off
    if 0 <= i <= len(seg) - 4:
        vptr = struct.unpack_from('<I', seg, i)[0]
        print('  MGR 实例 0x%08x（文件内 +0x%x） vptr = 0x%08x  → %s'
              % (base + MGR_INST_OFF, i, vptr,
                 '已构造（基址+0x%x）' % (vptr - base) if vptr > base else '未构造/非 vptr'))
        t = i + 4
        tbl = []
        for k in range(32):
            p = t + k * 40
            if p + 4 > len(seg):
                break
            tbl.append(struct.unpack_from('<I', seg, p)[0])
        print('  表格（+0x04 起 40B/条）前 24 条 id: %s' % ' '.join('%02x' % v for v in tbl[:24]))
    # 页面锚点：A/B/A 实验实测 1=tab1、8=设置页、翻回又是 1
    i = PAGE_IDX_OFF - start_off
    if 0 <= i <= len(seg) - 4:
        v = struct.unpack_from('<I', seg, i)[0]
        print('  当前页序号 = %d（0x%08x = 0x%x）' % (v, base + PAGE_IDX_OFF, v))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--tag', required=True, help='快照名，产物 dump/{bss,heap}_<tag>.bin')
    ap.add_argument('--heap', action='store_true', help='抓 [heap] 整段（菜单树若动态构建就在这里）')
    ap.add_argument('--mgr', action='store_true', help='只抓 MGR 实例附近 8KB')
    ap.add_argument('--range', help='模块内偏移范围 lo:hi（十六进制）')
    ap.add_argument('--pid', help='指定 im.elf pid（默认自动找）')
    a = ap.parse_args()

    sys.path.insert(0, HERE)
    import a7c_compat
    cam = a7c_compat.install(verbose=False)

    code, up = cam.sh('cat /proc/uptime', timeout=40)
    print('[相机] uptime = %s' % ((up or '').strip().split(' ')[0] or '?'))

    pid = a.pid or find_pid(cam)
    if not pid:
        print('找不到 im.elf 进程（相机没连上，或 UI 没起来）')
        return 2
    maps = read_maps(cam, pid)
    base, segs = module_base(maps)
    if not base:
        print('maps 里没有 viewUnified2.so —— 换 pid 或重启相机')
        return 2
    print('[映射] im.elf pid=%s  viewUnified2 基址 = 0x%08x  (%d 段)' % (pid, base, len(segs)))

    if a.heap:
        code, o = cam.sh("grep '\\[heap\\]' /proc/%s/maps" % pid, timeout=90)
        m = re.search(r'([0-9a-f]+)-([0-9a-f]+)', o or '')
        if not m:
            print('maps 里没有 [heap]')
            return 2
        addr, hi_a = int(m.group(1), 16), int(m.group(2), 16)
        length = hi_a - addr
        lo = addr - base
        print('[抓取] [heap] 0x%08x..0x%08x (%d 字节)' % (addr, hi_a, length))
    else:
        if a.range:
            lo, hi = [int(x, 16) for x in a.range.split(':')]
        elif a.mgr:
            # 起点必须和整段 .bss 一致（0xd01448），否则和旧快照对不上字节
            lo, hi = BSS_LO, BSS_LO + 0x2000
        else:
            lo, hi = BSS_OFF
        addr, length = base + lo, hi - lo
        print('[段] ' + '  '.join('0x%08x-0x%08x %s' % (s[0], s[1], s[2]) for s in segs))
        ok = any(s[0] <= addr < s[1] and s[2].startswith('rw') for s in segs)
        if not ok:
            print('! 目标起点 0x%08x 不在 viewUnified2 的可写映射里，放弃' % addr)
            return 2
        # 注意：不能按「命名段的末尾」裁剪。.bss 的尾部是紧邻的匿名映射
        # （maps 里没有文件名，我们只 grep 了 viewUnified2 的行），
        # 真实可读范围由 dd 自己探：读不满就是到底了。
        print('[抓取] 模块偏移 0x%08x..0x%08x → 绝对 0x%08x..0x%08x (%d 字节)'
              % (lo, hi, addr, addr + length, length))

    seg = fetch(cam, pid, addr, length)
    if seg is None:
        return 1
    os.makedirs(DUMP, exist_ok=True)
    pref = 'heap' if a.heap else 'bss'
    dst = os.path.join(DUMP, '%s_%s.bin' % (pref, a.tag))
    open(dst, 'wb').write(seg)
    meta = {'tag': a.tag, 'kind': pref, 'pid': pid, 'base': base, 'lo': lo,
            'addr': addr, 'len': len(seg), 'ts': time.time(),
            'uptime': (up or '').strip()}
    mp = os.path.join(DUMP, '%s_%s.json' % (pref, a.tag))
    json.dump(meta, open(mp, 'w'), indent=1)
    print('[保存] %s  %d 字节' % (dst, len(seg)))
    if not a.heap:
        summary(seg, lo, base)
    # 顺手扫一遍「id 连续、40 字节一条」的数组（位置不固定，不能认死偏移）
    try:
        from a7c_page_diff import find_tables
        hits = find_tables(seg, lo)
        if hits:
            for off, b, run in hits[:4]:
                print('  [数组] @0x%08x  id %02x..%02x  %d 条' % (off, b, b + run - 1, run))
        else:
            print('  [数组] 没找到「id 连续」的 40 字节数组')
    except Exception as ex:
        print('  [数组] 扫描跳过：%s' % ex)
    print('[元数据] %s（基址 0x%08x，后续差分按它换算）' % (mp, base))
    return 0


if __name__ == '__main__':
    sys.exit(main())
