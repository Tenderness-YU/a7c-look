#!/usr/bin/env python3
"""fmt_fat32.py —— 把大容量 SD 卡（>32 GB）格成 FAT32（Windows GUI 不支持 >32GB 的 FAT32）。

为什么需要：A7C 的 SD-Boot 引导壳（a7c_bootd）在开机早期用内核 vfat 挂 SD；
内核不带 exFAT → 卡必须是 FAT32。相机自己的“格式化”给的是 exFAT。

用法（Windows，需管理员权限，目标盘会被清空！）：
    python tools/fmt_fat32.py H:
    python tools/fmt_fat32.py H: --spc 64      # 每簇 64 扇区 = 32KB（默认）

参数按整卷容量自动算 FATSz32 / 簇数；写完回读 BPB 校验。
注意：写完格式后 Windows 可能缓 1~2 秒才认文件系统，再写文件即可。
"""
import argparse
import ctypes
import msvcrt
import os
import random
import struct
import sys
from ctypes import wintypes

SEC = 512


def plan(total_bytes, spc):
    tot = total_bytes // SEC
    rsv, nfat = 32, 2
    f = 16
    for _ in range(32):
        c = (tot - rsv - nfat * f) // spc
        f2 = ((c + 2) * 4 + SEC - 1) // SEC
        if f2 == f:
            break
        f = f2
    c = (tot - rsv - nfat * f) // spc
    assert 65525 < c < 0x0FFFFFF0, "cluster count %d out of FAT32 range" % c
    return tot, rsv, nfat, f, c


def build_bpb(tot, rsv, nfat, f, spc, label):
    volid = random.randint(0x10000000, 0xFFFFFFFF)
    b = bytearray(SEC)
    b[0:3] = b"\xEB\x58\x90"
    b[3:11] = b"MSWIN4.1"
    struct.pack_into("<HBHBHHBHHHII", b, 11, SEC, spc, rsv, nfat, 0, 0, 0xF8, 0, 63, 255, 0, tot)
    struct.pack_into("<IHHIHH", b, 36, f, 0, 0, 2, 1, 6)
    b[64], b[65], b[66] = 0x80, 0, 0x29
    struct.pack_into("<I", b, 67, volid)
    b[71:82] = (label[:11].ljust(11)).encode("ascii")
    b[82:90] = b"FAT32   "
    b[510:512] = b"\x55\xAA"
    return bytes(b)


def build_fsinfo(c):
    fi = bytearray(SEC)
    struct.pack_into("<I", fi, 0, 0x41615252)
    struct.pack_into("<I", fi, 484, 0x61417272)
    struct.pack_into("<I", fi, 488, c - 1)
    struct.pack_into("<I", fi, 492, 3)
    struct.pack_into("<I", fi, 508, 0xAA550000)
    return bytes(fi)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("drive", help="盘符，如 H: 或 H:\\")
    ap.add_argument("--spc", type=int, default=64, help="每簇扇区数（默认 64=32KB）")
    ap.add_argument("--label", default="A7CSD")
    ap.add_argument("--size", type=int, default=0, help="容量字节（默认自动取卷大小）")
    a = ap.parse_args()
    dv = a.drive if a.drive.endswith(":") else a.drive + ":"
    size = a.size
    if not size:
        k32 = ctypes.windll.kernel32
        k32.GetDiskFreeSpaceExW.argtypes = [wintypes.LPCWSTR] + [ctypes.POINTER(ctypes.c_ulonglong)] * 3
        tot, free, avail = ctypes.c_ulonglong(), ctypes.c_ulonglong(), ctypes.c_ulonglong()
        if not k32.GetDiskFreeSpaceExW(dv + "\\", ctypes.byref(avail), ctypes.byref(tot), ctypes.byref(free)):
            print("无法取卷大小：", dv)
            return 1
        size = tot.value
    tot, rsv, nfat, f, c = plan(size, a.spc)
    bs = build_bpb(tot, rsv, nfat, f, a.spc, a.label)
    fi = build_fsinfo(c)
    fat = bytearray(f * SEC)
    struct.pack_into("<III", fat, 0, 0x0FFFFF8, 0x0FFFFFFF, 0x0FFFFFFF)

    fh = open(r"\\.\\" + dv, "r+b", buffering=0)
    h = msvcrt.get_osfhandle(fh.fileno())
    k32 = ctypes.windll.kernel32
    ret = wintypes.DWORD()
    print("lock:", k32.DeviceIoControl(h, 0x00090018, None, 0, None, 0, ctypes.byref(ret), None),
          " dismount:", k32.DeviceIoControl(h, 0x00090020, None, 0, None, 0, ctypes.byref(ret), None))
    fh.seek(0)
    fh.write(bs)
    fh.seek(SEC)
    fh.write(fi)
    fh.seek(6 * SEC)
    fh.write(bs)
    fh.seek(7 * SEC)
    fh.write(fi)
    fh.seek(rsv * SEC)
    fh.write(bytes(fat))
    fh.seek((rsv + f) * SEC)
    fh.write(bytes(fat))
    fh.seek((rsv + nfat * f) * SEC)
    fh.write(bytes(a.spc * SEC))  # 清根簇
    fh.seek(0)
    chk = fh.read(512)
    ok = chk[3:11] == b"MSWIN4.1" and chk[82:90] == b"FAT32   " and chk[510:512] == b"\x55\xAA"
    k32.DeviceIoControl(h, 0x0009001C, None, 0, None, 0, ctypes.byref(ret), None)
    fh.close()
    print("FAT32: total_sectors=%d  fat_sz=%d  clusters=%d  cluster=%dKB  bpb_ok=%s" % (tot, f, c, a.spc * SEC // 1024, ok))
    return 0 if ok else 2


if __name__ == "__main__":
    sys.exit(main())
