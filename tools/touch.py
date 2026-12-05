#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""原生菜单全触控 —— 点行选中 + 自动进入 + 点页签切换 + 左右滑翻页。

每次开机都要重做（纯内存注入，掉电即恢复）。

    python tools/touch.py            # 安装
    python tools/touch.py --check    # 只看状态
    python tools/touch.py --remove   # 还原钩点

原理：一段 ARM 载荷写进 im.elf 代码段的空白区，挂两个钩点：

  移动钩 0x69D53D0（postMouseMove 入口，b.w）—— 只记起点坐标
  抬手钩 0x69D551C（释放路径内部，bl）      —— 判断点击/滑动，执行动作

为什么必须两个钩点：触摸链路里**只有移动事件带坐标**（r2=x, r3=y），
抬手时拿不到坐标。滑动需要两个点（起点+终点），所以移动时记、抬手时算。

**两个坑（都踩过）**

1. 抬手钩点的原厂指令每次会话都可能不同（同一个位置，目标可能是
   libObj+0x6183A4 或 libObj+0x11919D4，相差 11 MB）。所以载荷尾部的
   回跳地址不能写死，必须现场从原厂指令里解析出来。

2. 移动钩点必须用 `b.w` 而不是 `bl` —— `bl` 会覆盖 lr，回跳时死循环。

「进入」的实现：投递 ENTER 到 OSAL 输入队列（不是 C++ Event）。
`createEvent` 内部走 operator new（glibc malloc），而触摸钩子在输入泵的
持锁路径上，malloc 等锁 → 看门狗重启。OSAL 的 osal_valloc_msg_wait 走
消息堆、不碰 UI 锁，所以安全。键码 0x1AC（物理键码，不是事件 ID）。
"""
import argparse
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "deps"))

import a7c_compat                      # noqa: E402
import a7c_bss_grab as B               # noqa: E402

# ---- 常量（A7C 固件 2.03）--------------------------------------------
HOOK_MOV_VA = 0x69D53D0                # 移动钩点（postMouseMove 入口）
HOOK_REL_VA = 0x69D551C                # 抬手钩点（释放路径内部）
PAY_VA = 0x754FB00                     # 载荷落点（libObj 代码段末尾空白区）
PAY_LEN = 1604
PAY_OFF_RET = 0x5EE                    # 载荷里回跳地址所在的偏移
REL_ENTRY_OFF = 0x60                   # 载荷里抬手桩的入口偏移

MOV_ORIG = bytes([0x2D, 0xE9, 0xF0, 0x47])   # push.w {r4-r8,sb,sl,lr} —— 固定不变

TEMPLATE = os.path.join(ROOT, "payloads", "touch-menu.bin")
REMOTE_BIN = "/setting/zvc/touch-menu.bin"


def decode_bl(bs, addr):
    """解 Thumb-2 BL/B.W 的目标地址（两者编码只差 hw2 的 bit12）。"""
    hw1, hw2 = struct.unpack("<HH", bs)
    s = (hw1 >> 10) & 1
    imm10 = hw1 & 0x3FF
    j1 = (hw2 >> 13) & 1
    j2 = (hw2 >> 11) & 1
    imm11 = hw2 & 0x7FF
    i1 = (~(j1 ^ s)) & 1
    i2 = (~(j2 ^ s)) & 1
    imm = (s << 24) | (i1 << 23) | (i2 << 22) | (imm10 << 12) | (imm11 << 1)
    if s:
        imm -= (1 << 25)
    return addr + 4 + imm


def enc_branch(target, addr, is_bl):
    """编码 Thumb-2 BL（is_bl=True）或 B.W（False）。"""
    off = target - (addr + 4)
    s = (off >> 24) & 1
    i1 = (off >> 23) & 1
    i2 = (off >> 22) & 1
    imm10 = (off >> 12) & 0x3FF
    imm11 = (off >> 1) & 0x7FF
    j1 = ((~i1) ^ s) & 1
    j2 = ((~i2) ^ s) & 1
    hw1 = 0xF000 | (s << 10) | imm10
    hw2 = (0xC000 if is_bl else 0x8000) | (j1 << 13) | (1 << 12) | (j2 << 11) | imm11
    return struct.pack("<HH", hw1, hw2)


def enc_mov(imm16, rd, is_movt):
    """编码 MOVW/MOVT（Thumb-2）。"""
    imm4 = (imm16 >> 12) & 0xF
    i = (imm16 >> 11) & 1
    imm3 = (imm16 >> 8) & 7
    imm8 = imm16 & 0xFF
    hw1 = (0xF2C0 if is_movt else 0xF240) | (i << 10) | imm4
    hw2 = (imm3 << 12) | (rd << 8) | imm8
    return struct.pack("<HH", hw1, hw2)


def dec_mov(lo_bytes, hi_bytes):
    """解 MOVW/MOVT 的 16 位立即数。"""
    def one(hw1b, hw2b):
        hw1 = struct.unpack("<H", hw1b)[0]
        hw2 = struct.unpack("<H", hw2b)[0]
        return (((hw1 & 0xF) << 12) | (((hw1 >> 10) & 1) << 11)
                | (((hw2 >> 12) & 7) << 8) | (hw2 & 0xFF))
    lo = one(lo_bytes[0:2], lo_bytes[2:4])
    hi = one(hi_bytes[0:2], hi_bytes[2:4])
    return (hi << 16) | lo


def build_payload(return_to):
    """按当前原厂目标生成载荷（只改回跳那两条 movw/movt）。"""
    data = bytearray(open(TEMPLATE, "rb").read())
    if len(data) != PAY_LEN:
        raise SystemExit("模板大小不对：%d（应为 %d）" % (len(data), PAY_LEN))
    th = return_to | 1                      # Thumb 位
    data[PAY_OFF_RET:PAY_OFF_RET + 4] = enc_mov(th & 0xFFFF, 12, False)
    data[PAY_OFF_RET + 4:PAY_OFF_RET + 8] = enc_mov((th >> 16) & 0xFFFF, 12, True)
    return bytes(data)


def wr4(cam, pid, va, bs):
    """往 /proc/pid/mem 写 4 字节（用八进制转义避开引号/管道问题）。"""
    esc = "".join("\\%o" % b for b in bs)
    cam.sh("printf '%s' | busybox dd of=/proc/%s/mem bs=1 seek=%s count=4 2>&1"
           % (esc, pid, va), timeout=90)


def main():
    ap = argparse.ArgumentParser(description="原生菜单全触控")
    ap.add_argument("--check", action="store_true", help="只看状态，不修改")
    ap.add_argument("--remove", action="store_true", help="还原钩点（卸载）")
    args = ap.parse_args()

    cam = a7c_compat.install(verbose=False)
    j = cam.C()
    pid = int(B.find_pid(cam))

    mov_now = B.fetch(cam, pid, HOOK_MOV_VA, 4)
    rel_now = B.fetch(cam, pid, HOOK_REL_VA, 4)
    if not mov_now or not rel_now:
        raise SystemExit("读不到钩点")

    mov_patched = (mov_now != MOV_ORIG)
    rel_patched = (rel_now not in (bytes([0x79, 0xF3, 0x5A, 0xDA]),
                                   bytes([0xFF, 0xF7, 0x42, 0xFF])))

    if args.check:
        print("移动钩点 : %s  %s" % (mov_now.hex(" "),
                                    "已装" if mov_patched else "原厂"))
        print("抬手钩点 : %s  %s" % (rel_now.hex(" "),
                                    "已装" if rel_patched else "原厂"))
        back = B.fetch(cam, pid, PAY_VA, 16)
        print("载荷区   : %s" % (back.hex(" ") if back else "读取失败"))
        if mov_patched and rel_patched:
            print("状态     : 已安装（四项功能可用）")
        elif mov_patched or rel_patched:
            print("状态     : 半装（建议重跑一次）")
        else:
            print("状态     : 未安装")
        return 0

    # ---- 先撤钩，才能读到原厂指令 -------------------------------------
    if rel_patched or mov_patched:
        payload = B.fetch(cam, pid, PAY_VA, PAY_LEN)
        if payload and len(payload) == PAY_LEN:
            target = dec_mov(payload[PAY_OFF_RET:PAY_OFF_RET + 4],
                             payload[PAY_OFF_RET + 4:PAY_OFF_RET + 8])
        else:
            target = 0
        if target < 0x1000:
            raise SystemExit("载荷已被清空，读不到原厂回跳目标。\n"
                             "请拔电池重启后再跑（钩点会一起消失）。")
        print("从载荷读回原厂目标: 0x%08X" % target)
        if mov_patched:
            wr4(cam, pid, HOOK_MOV_VA, MOV_ORIG)
        if rel_patched:
            wr4(cam, pid, HOOK_REL_VA, enc_branch(target & ~1, HOOK_REL_VA, True))
        mov_now = B.fetch(cam, pid, HOOK_MOV_VA, 4)
        rel_now = B.fetch(cam, pid, HOOK_REL_VA, 4)
        print("撤钩后   : 移动 %s / 抬手 %s" % (mov_now.hex(" "), rel_now.hex(" ")))

    if args.remove:
        print("已还原钩点（载荷内容无害，重启即清空）")
        return 0

    # ---- 校验原厂 -----------------------------------------------------
    if mov_now != MOV_ORIG:
        raise SystemExit("移动钩点原厂不符：%s（期望 %s）"
                         % (mov_now.hex(" "), MOV_ORIG.hex(" ")))
    target = decode_bl(rel_now, HOOK_REL_VA)
    print("原厂抬手 : %s  -> 0x%08X" % (rel_now.hex(" "), target))

    # ---- 写载荷 -------------------------------------------------------
    payload = build_payload(target)
    st, _ = j.write_file("/tmp/jiritsu/touch.bin", payload)
    if st != 0:
        raise SystemExit("写 /tmp 失败 st=%s" % st)
    cam.sh("cp /tmp/jiritsu/touch.bin %s" % REMOTE_BIN, timeout=40)

    rc, _ = cam.sh("busybox dd if=%s of=/proc/%d/mem bs=1 seek=%d count=%d 2>&1"
                   % (REMOTE_BIN, pid, PAY_VA, PAY_LEN), timeout=120)
    if rc != 0:
        raise SystemExit("写载荷失败 rc=%s" % rc)

    back = B.fetch(cam, pid, PAY_VA, PAY_LEN)
    if back != payload:
        print("回读不一致 ❌ 不打钩点")
        if back:
            for i in range(min(len(back), len(payload))):
                if back[i] != payload[i]:
                    print("  首个差异 @+0x%x: 远程 %02x 本地 %02x"
                          % (i, back[i], payload[i]))
                    break
        return 1
    print("载荷写入 : MATCH ✅（%d 字节）" % PAY_LEN)

    # ---- 打钩点前再确认原厂没变 ---------------------------------------
    if B.fetch(cam, pid, HOOK_MOV_VA, 4) != MOV_ORIG:
        raise SystemExit("移动钩点原厂在写入期间变了，中止")
    if B.fetch(cam, pid, HOOK_REL_VA, 4) != rel_now:
        raise SystemExit("抬手钩点原厂在写入期间变了，中止")

    wr4(cam, pid, HOOK_MOV_VA, enc_branch(PAY_VA, HOOK_MOV_VA, False))
    wr4(cam, pid, HOOK_REL_VA, enc_branch(PAY_VA + REL_ENTRY_OFF, HOOK_REL_VA, True))

    mov_after = B.fetch(cam, pid, HOOK_MOV_VA, 4)
    rel_after = B.fetch(cam, pid, HOOK_REL_VA, 4)
    print("移动钩点 : %s ✅" % mov_after.hex(" "))
    print("抬手钩点 : %s ✅" % rel_after.hex(" "))

    print("\n完成。按 MENU 打开原生菜单：")
    print("  · 点某一行   → 高亮跳过去并自动进入")
    print("  · 点顶部页签 → 切换页签")
    print("  · 行区左右滑 → 本页签内翻页")
    return 0


if __name__ == "__main__":
    sys.exit(main())
