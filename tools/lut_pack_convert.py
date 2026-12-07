#!/usr/bin/env python3
"""lut_pack_convert.py - 把上游 look 包（v1/v2）转成我们用的两种产物

输入：ZVLOOK01 bundle（v1 = 2156 B/档，v2 = 2204 B/档）
输出：
  --bundle  <out.bin>   v2 bundle（2204 B/档，尾部 CRC32）→ luts/builtin18.bin
  --raw     <out.raw>   18 × 2048 内核报文                     → /setting/zvc/builtin18.raw

用法：
    python tools/lut_pack_convert.py 上游包.bin \\
        --bundle luts/builtin18.bin --raw out/builtin18.raw [--names 名字表.tsv]

名字表格式（可选）：每行  id<TAB>显示名   —— 显示名会写进条目的 +32..63

字段映射（反推自 raw 与 bundle 的字节比对）：
    内核报文 +0    slot              ← 序号
             +4    grid 使能         ← e+100 的 bit0
             +8    matrix[9]  (18 B) ← e+112..129
             +26   coef[8]    (16 B) ← e+132..147   ← 丢了这段画面会变黑白
             +42   pad (2 B) = 0
             +44   gamma[96] (384 B) ← e+148..531
             +428  grid[405](1620 B) ← e+532..2151
"""
import argparse
import struct
import zlib

MAGIC = b'ZVLOOK01'
HDR = 20
V1_ENTRY = 2156
V2_ENTRY = 2204
PKT = 2048
COMMON = 2152          # v1/v2 共有的数据区长度（之后 v2 多 48 B 微调区 + 4 B CRC）


def read_bundle(path):
    d = open(path, 'rb').read()
    if d[:8] != MAGIC:
        raise SystemExit('%s 不是 ZVLOOK01 bundle' % path)
    ver, cnt, stride = struct.unpack_from('<III', d, 8)
    if len(d) != HDR + cnt * stride + 4:
        raise SystemExit('长度不符: %d != %d' % (len(d), HDR + cnt * stride + 4))
    if stride not in (V1_ENTRY, V2_ENTRY):
        raise SystemExit('未知 stride %d' % stride)
    entries = [d[HDR + i * stride:HDR + (i + 1) * stride] for i in range(cnt)]
    return ver, entries


def entry_id(e):
    return e[:32].rstrip(b'\0').decode('utf-8', 'replace')


def entry_name(e):
    return e[32:64].rstrip(b'\0').decode('utf-8', 'replace')


def set_name(e, name):
    b = name.encode('utf-8')[:31]
    e[32:64] = b + b'\0' * (32 - len(b))


def to_v2(e, salt=0):
    """v1/v2 → 2204 B（补 48 B 微调区 + 4 B CRC）
    salt=1 时把微调区末字节置 1：decode_entry 不读这段，只为把 CRC 改开，
    避开「两份不同内容算出同一个 CRC32」导致内核误判已驻留。"""
    body = bytearray(e[:COMMON])            # 含 matrix 与 coef，不能丢
    body += b'\0' * (2200 - len(body))      # 48 B 微调区留 0（我们的浮层自己维护）
    if salt:
        body[-1] = 1
    body += struct.pack('<I', zlib.crc32(bytes(body)) & 0xFFFFFFFF)
    return bytes(body)


def to_pkt(e, slot):
    """→ 2048 B 内核报文"""
    p = bytearray(PKT)
    struct.pack_into('<I', p, 0, slot)
    struct.pack_into('<I', p, 4, struct.unpack_from('<I', e, 100)[0] & 1)
    p[8:26] = e[112:130]        # matrix[9]
    p[26:42] = e[132:148]       # coef[8]
    p[44:428] = e[148:532]      # gamma[96]
    p[428:2048] = e[532:2152]   # grid[405]
    return bytes(p)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('src')
    ap.add_argument('--bundle', help='输出 v2 bundle')
    ap.add_argument('--raw', help='输出 18×2048 raw')
    ap.add_argument('--names', help='id<TAB>显示名 表')
    ap.add_argument('--salt', type=int, default=0,
                    help='把第 N 档（0 起）微调区最后一个字节置 1，用来避开 CRC32 撞车'
                         '（实测两份内容不同的包能算出同一个 CRC，会导致内核误判"已驻留"）')
    a = ap.parse_args()

    ver, entries = read_bundle(a.src)
    print('源: %s  ver=%d  %d 档' % (a.src, ver, len(entries)))

    table = {}
    if a.names:
        for line in open(a.names, encoding='utf-8'):
            line = line.rstrip('\n')
            if not line or '\t' not in line:
                continue
            k, v = line.split('\t', 1)
            table[k.strip()] = v.strip()
        print('名字表: %d 条' % len(table))

    out = []
    for i, e in enumerate(entries):
        e = bytearray(e)
        lid = entry_id(e)
        if lid in table:
            set_name(e, table[lid])
        out.append(bytes(e))
        print('  %2d  %-20s → %s' % (i + 1, lid, entry_name(e)))

    if a.bundle:
        body = bytearray()
        for i, e in enumerate(out):
            body += to_v2(e, 1 if i == a.salt else 0)
        f = bytearray(MAGIC + struct.pack('<III', 2, len(out), V2_ENTRY) + body)
        f += struct.pack('<I', zlib.crc32(bytes(f)) & 0xFFFFFFFF)
        open(a.bundle, 'wb').write(f)
        print('bundle: %s  %d B  %d 档  (尾部 CRC=%08x)'
              % (a.bundle, len(f), len(out), struct.unpack_from('<I', f, len(f) - 4)[0]))

    if a.raw:
        raw = bytearray()
        for i, e in enumerate(out):
            raw += to_pkt(e, i)
        open(a.raw, 'wb').write(raw)
        print('raw: %s  %d B  crc32=%08x  ← 写进 look203.c 的 BUILTIN_DIGEST'
              % (a.raw, len(raw), zlib.crc32(bytes(raw)) & 0xFFFFFFFF))


if __name__ == '__main__':
    main()
