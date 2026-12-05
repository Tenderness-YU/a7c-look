#!/usr/bin/env python3
"""a7c_compat.py - A7C 的 jiritsu 通道兼容层

## 为什么需要

A7M3 4.04 的 `libJiritsu.so` 有两套文件接口：
  * FileControl（pFunc `0xff01`，按文件名）—— 上游 cam.py 的 read/write/health 全用它；
  * 路径式（`SET_FILE_PATH 0x400f` + `SET_FILE2 0x4010` / `GET_FILE2 0x4011`）——
    上游只在 deploy_payload 里用。

**A7C（2.03）只保留路径式**：实测 FileControl 一律返回 `128`，而路径式写入
`A7C-PROBE-OK` 能原样读回。于是上游 `connect(verify=True)` 在 health() 处就判定
「通道无响应」，整条工具链在 A7C 上直接死掉——并不是相机不支持，是接口换了一代。

本模块做三件事，其余逻辑（认证、注入、自愈、脚本执行）完全复用上游：
  1. `patch_msc_pid()`  A7C 的 MSC PID 是 0x0D29（不是 A7M3 的 0x0C02/0x0D95），自动发现；
  2. `patch_health()`  存活探测改用 `0x4001 MODE`（路径式 GET 也可以，但 MODE 更便宜）；
  3. `patch_io()`      cam.read / cam.write / cam.ensure_mount 换成路径式接口。

要求：只兼容成功码 `0`；上游代码期望「成功 = 1」，这层做了 0→1 的归一化。

## 用法

    import a7c_compat
    a7c_compat.install()          # 必须在 import cam 之后、用 cam 之前调用
    import cam
    code, out = cam.sh('uname -a')
"""
import os
import sys
import time

SONY_VID = 0x054C
MSC_PIDS_KNOWN = (0x0C02, 0x0D95)      # 上游硬编码的 A7M3 / ZV-E10 口径


def _usb_backend():
    import usb.backend.libusb1
    import libusb_package
    return usb.backend.libusb1.get_backend(find_library=libusb_package.find_library)


def find_msc_pid():
    """返回总线上「带 Mass Storage 接口（class 8）」的 Sony 设备 PID"""
    import usb.core
    be = _usb_backend()
    for d in usb.core.find(find_all=True, idVendor=SONY_VID, backend=be):
        try:
            for cfg in d:
                for intf in cfg:
                    if intf.bInterfaceClass == 8:
                        return d.idProduct
        except Exception:
            continue
    return None


def patch_msc_pid(jiritsu_lib, verbose=True):
    pid = find_msc_pid()
    if pid is None:
        return None
    old = jiritsu_lib.MSC_PID
    if old != pid:
        jiritsu_lib.MSC_PID = pid
        # MODE_HINT 只是给人看的，顺手补一条
        try:
            jiritsu_lib.MODE_HINT.setdefault(pid, '大容量存储 MSC（本工具需要的模式）')
        except Exception:
            pass
        if verbose:
            print('[compat] MSC PID 0x%04x -> 0x%04x（按 MSC 接口自动发现）' % (old, pid))
    return pid


def patch_health(jiritsu_lib):
    def health(j):
        try:
            st, _ = j.jiritsu(0x4001, retries=0)     # JIRITSU_MODE：纯存活探测
            return st == 0
        except Exception:
            return False
    jiritsu_lib.health = health
    return health


def patch_io(cam, jiritsu_lib, verbose=True):
    """把 cam 的 read/write/ensure_mount 从 FileControl 换成路径式"""

    def read(path):
        st, data = cam.C().read_file(path)           # 0x400f + 0x4011
        return (1 if st == 0 else st), data

    def write(path, data):
        st, _ = cam.C().write_file(path, data)       # 0x400f + 0x4010
        return (1 if st == 0 else st), b''

    def ensure_mount():
        """jiritsu 分区是否可用：能读到 tmmc.jit 就算挂好；
        读不到就发一次 MOUNT（幂等），不再反复告警。"""
        if getattr(ensure_mount, '_done', False):
            return True
        ok = False
        try:
            ok = read('/tmp/jiritsu/tmmc.jit')[0] == 1
        except Exception:
            pass
        if not ok:
            try:
                cam.C().jiritsu(0x4002)
                time.sleep(0.6)
                ok = read('/tmp/jiritsu/tmmc.jit')[0] == 1
            except Exception:
                pass
            if ok and verbose:
                print('[compat] 已重新挂载 /tmp/jiritsu')
        ensure_mount._done = ok
        return ok

    cam.read = read
    cam.write = write
    cam.ensure_mount = ensure_mount
    return read, write, ensure_mount


def install(camtool=None, verbose=True):
    """一步到位：找到 camtool 目录 → patch PID / health / IO。返回 cam 模块。"""
    if camtool is None:
        here = os.path.dirname(os.path.abspath(__file__))      # deps/
        camtool = here
    if not os.path.isdir(camtool):
        raise SystemExit('找不到 camtool 目录: %s' % camtool)
    os.environ.setdefault('PMCA_ROOT', os.path.join(camtool, 'Sony-PMCA-RE-master'))
    os.environ.setdefault('CAM_USB_TIMEOUT', '30000')
    if camtool not in sys.path:
        sys.path.insert(0, camtool)

    import jiritsu_lib as jl
    patch_msc_pid(jl, verbose)
    patch_health(jl)
    import cam
    patch_io(cam, jl, verbose)
    return cam


if __name__ == '__main__':
    cam = install()
    print('cam 模块已就绪；示例：cam.sh("uname -a")')
