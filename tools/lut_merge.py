#!/usr/bin/env python3
"""lut_merge.py —— 把多个 ZVLOOK01 v2 包合并成一个（按 id 去重，可排除指定 id）

用法：
    # 列出各包内容
    python tools/lut_merge.py --list ../zv-e10-custom-lut/looks/bundles/*.bin

    # 合并 sony/fuji/kodak/leica/ricoh，排除内置 18 档，输出到 SD 卡目录
    python tools/lut_merge.py --out luts/sd_extra36.bin \
        ../zv-e10-custom-lut/looks/bundles/{sony-complete-10,fuji-complete-12,kodak-film-14,leica-looks-12,ricoh-gr3-6}.bin \
        --exclude luts/builtin18.bin

包格式（v2，见 src/lut_load.c）：
    header  20 B  = <8s III : magic, ver=2, count, stride=2204
    entries count × 2204
    tail    4 B   = crc32(header + entries)
"""
import argparse
import os
import struct
import sys
import zlib

HEADER = 20
STRIDE = 2204
NAME_OFF, NAME_LEN = 32, 64
ID_OFF, ID_LEN = 0, 32


def parse(path):
    d = open(path, 'rb').read()
    if len(d) < HEADER + 4:
        raise ValueError('%s: 文件太小' % path)
    magic, ver, count, stride = struct.unpack_from('<8sIII', d, 0)
    if ver != 2 or stride != STRIDE:
        raise ValueError('%s: 不是 v2 包（ver=%d stride=%d）' % (path, ver, stride))
    if len(d) != HEADER + count * stride + 4:
        raise ValueError('%s: 长度与 count 不符' % path)
    out = []
    for i in range(count):
        e = d[HEADER + i * stride: HEADER + (i + 1) * stride]
        lid = e[ID_OFF:ID_OFF + ID_LEN].split(b'\0')[0].decode('utf-8', 'replace')
        nm = e[NAME_OFF:NAME_OFF + NAME_LEN].split(b'\0')[0].decode('utf-8', 'replace')
        out.append((lid, nm, e))
    return magic, out


def build(magic, entries):
    hdr = struct.pack('<8sIII', magic, 2, len(entries), STRIDE)
    body = hdr + b''.join(e for _l, _n, e in entries)
    return body + struct.pack('<I', zlib.crc32(body) & 0xFFFFFFFF)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('bundles', nargs='*')
    ap.add_argument('--out')
    ap.add_argument('--exclude', help='排除这个包里已有的 id')
    ap.add_argument('--list', action='store_true')
    args = ap.parse_args()

    if not args.bundles:
        ap.print_help()
        return 1

    exclude = set()
    if args.exclude:
        _m, ex = parse(args.exclude)
        exclude = {lid for lid, _n, _e in ex}
        print('排除 %d 档（来自 %s）' % (len(exclude), os.path.basename(args.exclude)))

    seen, entries, magic = set(), [], None
    for path in args.bundles:
        m, items = parse(path)
        magic = magic or m
        print('%-28s %2d 档' % (os.path.basename(path), len(items)))
        for lid, nm, e in items:
            if lid in seen or lid in exclude:
                continue
            seen.add(lid)
            entries.append((lid, nm, e))
            print('   + %-24s %s' % (lid, nm))

    print('合计 %d 档' % len(entries))
    if args.list or not args.out:
        return 0

    blob = build(magic, entries)
    open(args.out, 'wb').write(blob)
    print('已写出 %s  %d B  %d 档' % (args.out, len(blob), len(entries)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
