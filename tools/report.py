#!/usr/bin/env python3
"""report.py - 一次性收集现场信息，输出一段可直接贴给开发者的文本

只读，不写相机任何东西。

用法：
  python tools/report.py
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "deps"))

HOOK_OFF = 0x61851C           # 浮层钩点（libObj 内偏移，dlopen 桩）
CAVE_OFF = 0x11919D4          # 载荷洞穴（不是钩点，别搞混）
HOOK_OK = "79 f3 5a da"       # 装上之后这 4 字节


def main():
    import a7c_compat
    cam = a7c_compat.install(verbose=False)

    def sh(cmd, t=30):
        try:
            rc, out = cam.sh(cmd, timeout=t)
            return (out or "").strip()
        except Exception as exc:  # noqa: BLE001
            return "<%s>" % type(exc).__name__

    def first_int(text, default=0):
        m = re.search(r"\b(\d+)\b", text or "")
        return int(m.group(1)) if m else default

    L = []
    L.append("=== A7C LOOK 现场信息 ===")
    L.append("固件      : %s" % sh("cat /version.txt"))
    L.append("uptime    : %s  (秒)" % (sh("cat /proc/uptime").split(" ")[0]))
    cmd = sh("cat /proc/cmdline")
    m = re.search(r"warm\.mode=(\d)", cmd)
    L.append("warm.mode : %s" % (m.group(1) if m else "?"))

    mod = sh("grep zvc /proc/modules")
    L.append("内核模块  : %s" % (mod[:70] if mod else "未加载"))
    L.append("LUT digest: %s" % (sh("cat /setting/zvc/a7c_digest") or "无"))

    # 菜单模块靠这个桩拉起；桩被换回原厂就长按 MENU 无反应
    ls = sh("ls -l /tmp/jiritsu/libJit.so")
    size = first_int(ls.split()[-1]) if ls else 0
    for ln in ls.splitlines():
        f = ln.split()
        if len(f) >= 5 and f[0].startswith("-"):
            try:
                size = int(f[4])
            except ValueError:
                pass
    L.append("libJit 桩 : %d B %s" % (size, "" if size > 1024 else "（原厂 440B，菜单不会加载）"))

    pid = (sh("pidof im.elf").split(" ")[0] or "").strip()
    L.append("im.elf pid: %s" % (pid or "?"))
    if pid:
        n = sh("grep -c menusfx /proc/%s/maps" % pid, t=45)
        L.append("菜单映射  : %s 段" % (n if n.isdigit() else "?"))
        base = 0
        maps = sh("grep -F libObj.so /proc/%s/maps" % pid, t=45)
        mm = re.match(r"^([0-9a-fA-F]+)-", maps.splitlines()[0]) if maps.strip() else None
        if mm:
            base = int(mm.group(1), 16)
        L.append("libObj    : 0x%08X" % base)
        if base:
            # 相机 busybox 没有 od/hexdump，只能走 python 侧读取
            try:
                import a7c_bss_grab as B
                raw = B.fetch(cam, int(pid), base + HOOK_OFF, 4)
                hb = raw.hex(" ") if raw else "?"
            except Exception as exc:  # noqa: BLE001
                hb = "<%s>" % type(exc).__name__
            L.append("浮层钩点  : %s %s" % (hb, "" if hb == HOOK_OK else "（不是我们的）"))

    # 音效菜单的 GOT 钩子（ObjPin::Send）：指向 menusfx 里才算还挂着
    if pid and base:
        got = 0
        try:
            import a7c_bss_grab as B
            raw = B.fetch(cam, int(pid), base + 0x13D405C, 4)
            got = struct.unpack("<I", raw)[0] if raw else 0
        except Exception:  # noqa: BLE001
            pass
        alive = False
        if got:
            for ln in sh("grep -F menusfx /proc/%s/maps" % pid, t=45).splitlines():
                mm2 = re.match(r"^([0-9a-fA-F]+)-([0-9a-fA-F]+)", ln)
                if mm2 and int(mm2.group(1), 16) <= got < int(mm2.group(2), 16):
                    alive = True
                    break
        L.append("菜单钩子槽: 0x%08X %s" % (got, "" if alive else "（已不在 menusfx 里 → 长按 MENU 无反应）"))

    ui = sh("ls /tmp/a7c-look-ui*.so 2>/dev/null")
    L.append("浮层库    : %d 个" % len([x for x in ui.split() if x.endswith(".so")]))

    tail = sh("tail -n 12 /tmp/jiritsu/m3mnuu.log 2>/dev/null", t=45)
    L.append("")
    L.append("--- 菜单日志尾部 ---")
    L.append(tail or "(空)")

    print("\n".join(L))
    return 0


if __name__ == "__main__":
    sys.exit(main())
