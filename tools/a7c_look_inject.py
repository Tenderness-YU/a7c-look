#!/usr/bin/env python3
"""Inject the A7C FW 2.03 self-drawn LOOK overlay (RAM only, no LUT kmod).

Default: inject UI + payload + hook, in that order.  The hook is written last
so a failure before that point leaves the camera untouched.

换版安全流程（默认）：先写 /tmp/jiritsu/look_stop 让旧实例自行退场，再恢复
hook/cave 到原厂，最后注入新库。**新库文件名必须与旧库不同**——就地覆盖一个
已被 mmap 执行中的 .so 会让旧实例的代码页被截断，这是「第一次注入必崩」的
直接原因。

Rollback: python tools/a7c_look_inject.py --rollback
  restores the original hook bytes, zeroes the cave, removes the UI lib/logs.
"""
import hashlib
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "deps"))
import a7c_compat  # noqa: E402

PID = 162
HOOK_OFF = 0x61851C
CAVE_OFF = 0x11919D4
HOOK_ORIG = bytes.fromhex("fff742ff")

UI_LOCAL = os.environ.get(
    "LOOK_UI", os.path.join(ROOT, "payloads", "look.so"))
PAY_LOCAL = os.environ.get(
    "LOOK_PAY", os.path.join(ROOT, "payloads", "payload_kit.bin"))
HOOK_LOCAL = os.path.join(ROOT, "payloads", "hook203.bin")
UI_REMOTE = "/tmp/a7c-look-ui31.so"


def apply_version(ver):
    """按版本号推导远端库名与本地载荷。

    不要用环境变量传远端绝对路径：Git Bash / MSYS 会把 `/tmp/xxx` 这类值
    自动改写成 `C:/Users/.../AppData/Local/Temp/xxx`，于是相机上的 cp 目标
    变成一个不存在的 Windows 路径（表现为 cp: can't create 'C:/...'）。
    """
    global UI_REMOTE, PAY_LOCAL
    UI_REMOTE = "/tmp/a7c-look-ui%d.so" % ver
    # 从固定模板生成对应版本的载荷：只有 512 处那 32 字节的库路径不同。
    tpl = os.path.join(ROOT, "payloads", "payload_kit.bin")
    dst = os.path.join(ROOT, "build", "payload_kit_ui%d.bin" % ver)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    base = open(tpl, "rb").read()
    path = UI_REMOTE.encode()
    if len(path) > 32:
        raise SystemExit("版本号太长，载荷路径超过 32 字节")
    open(dst, "wb").write(base[:512] + path + b"\0" * (32 - len(path)) + base[544:])
    PAY_LOCAL = dst

STOP_FILE = "/tmp/jiritsu/look_stop"

T_UI = "/tmp/jiritsu/_look_ui.so"
T_PAY = "/tmp/jiritsu/_look_payload.bin"
T_HOOK = "/tmp/jiritsu/_look_hook.bin"
T_RB = "/tmp/jiritsu/_look_rb.bin"


def sh(cam, cmd, timeout=40):
    return cam.sh(cmd, timeout=timeout)


def connect():
    cam = None
    for i in range(5):
        try:
            cam = a7c_compat.install(verbose=False)
            break
        except Exception as exc:  # noqa: BLE001
            print("连接重试 %d: %s" % (i + 1, str(exc)[:100]), flush=True)
            time.sleep(3)
    if cam is None:
        raise SystemExit("无法连接相机")
    return cam


def libobj_base(cam):
    out = sh(cam, "grep -F libObj.so /proc/%d/maps" % PID, timeout=25)[1]
    line = out.splitlines()[0] if out.strip() else ""
    m = re.match(r"^([0-9a-fA-F]+)-", line)
    if not m:
        raise SystemExit("未找到 libObj.so 基址")
    return int(m.group(1), 16)


def read_mem(cam, j, va, n):
    rc, _ = sh(cam, "dd if=/proc/%d/mem of=%s bs=1 skip=%d count=%d 2>/dev/null"
               % (PID, T_RB, va, n), timeout=90)
    if rc != 0:
        return None
    st, data = j.read_file(T_RB)
    if st != 0 or not data:
        return None
    return data[:n]


def write_mem_file(cam, remote_file, va, bs, skip, count=1):
    cmd = "dd if=%s of=/proc/%d/mem bs=%d seek=%d count=%d 2>/dev/null" % (
        remote_file, PID, bs, skip, count)
    return sh(cam, cmd, timeout=90)


def sha(b):
    return hashlib.sha256(b).hexdigest()


def verify_local():
    for p in (UI_LOCAL, PAY_LOCAL, HOOK_LOCAL):
        if not os.path.exists(p):
            raise SystemExit("本地文件不存在: " + p)
    ui = open(UI_LOCAL, "rb").read()
    # 相机侧读文件接口只接受 512 字节倍数的大小（非对齐大小稳定返回
    # st=268435969、len=0，实测 19964/19960 都失败、24576/16384/4096 都成功）。
    # ELF 尾部补零不影响加载（按 program header 映射），但能让回读校验通过。
    if len(ui) % 512:
        ui += b"\0" * (512 - len(ui) % 512)
    pay = open(PAY_LOCAL, "rb").read()
    hook = open(HOOK_LOCAL, "rb").read()
    if len(pay) != 688:
        raise SystemExit("payload 必须是 688 B")
    if hook.hex() != "79f35ada":
        raise SystemExit("hook 字节不对: " + hook.hex())
    return ui, pay, hook


def precheck(cam, j, base, allow_lut=False):
    mods = sh(cam, "grep -i zvc /proc/modules", timeout=20)[1].strip()
    if mods:
        if allow_lut:
            print("保留已有 zvc 模块:", mods)
        else:
            raise SystemExit("已有 zvc 模块，先停止（如要保留请加 --allow-lut）")
    hook_va = base + HOOK_OFF
    cave_va = base + CAVE_OFF
    h = read_mem(cam, j, hook_va, 4)
    if h != HOOK_ORIG:
        raise SystemExit("hook 原字节不是 ff f7 42 ff，实际 %s" % (h.hex(" ") if h else "读取失败"))
    c = read_mem(cam, j, cave_va, 688)
    if c is None or not all(b == 0 for b in c):
        raise SystemExit("cave 不是全 0，拒绝注入")
    print("预检通过：hook 原厂、cave 全 0%s" %
          ("" if allow_lut else "、无 zvc 模块"))


def retire_old(cam, j, base):
    """让可能仍在运行的旧实例退场，并把 hook/cave 还原到原厂。

    defer15 起每个实例都轮询 STOP_FILE；更早的版本没有这个轮询，所以对这
    一步只是尽力而为。真正的保险是「换库一律换新文件名」——绝不在旧实例
    还映射着的时候覆盖它的文件。
    """
    hook = read_mem(cam, j, base + HOOK_OFF, 4)
    if hook is None:
        raise SystemExit("读取 hook 失败")
    if hook == HOOK_ORIG:
        print("[0/4] hook 已是原厂，无旧实例需要退场")
        return False

    print("[0/4] 检测到旧实例仍在，先让它退场")
    sh(cam, "mkdir -p /tmp/jiritsu", timeout=20)
    print("  write stop:", j.write_file(STOP_FILE, b"1"))
    time.sleep(1.6)
    # 注意：路径式接口只能读 /tmp/jiritsu 下的文件，读 /tmp/u.log 要用 cat。
    tail = sh(cam, "cat /tmp/u.log 2>/dev/null", timeout=25)[1] or ""
    print("  /tmp/u.log 尾部:", repr(tail[-12:]), "（含 S 表示旧实例已自行退场）")

    print("  恢复原厂 hook")
    print("  write orig hook:", j.write_file(T_HOOK, HOOK_ORIG))
    rc, out = write_mem_file(cam, T_HOOK, base + HOOK_OFF, 4, (base + HOOK_OFF) // 4)
    print("  hook dd:", rc, out)
    zero = b"\0" * 688
    j.write_file(T_PAY, zero)
    rc, out = write_mem_file(cam, T_PAY, base + CAVE_OFF, 1, base + CAVE_OFF, len(zero))
    print("  cave dd:", rc, out)
    sh(cam, "rm -f %s" % STOP_FILE, timeout=20)
    time.sleep(0.3)
    return True


def read_remote(cam, j, path, n):
    """用 dd 把相机上的文件搬到 jiritsu 分区再读回（单次读上限 24576）。"""
    out = bytearray()
    off = 0
    while off < n:
        want = min(24576, n - off)
        sh(cam, "rm -f " + T_RB, timeout=20)
        rc, _ = sh(cam, "dd if=%s of=%s bs=24576 skip=%d count=1 2>/dev/null"
                   % (path, T_RB, off // 24576), timeout=90)
        if rc != 0:
            return None
        st, d = j.read_file(T_RB)
        if st != 0 or not d:
            return None
        out += d[:want]
        off += want
    return bytes(out)


def put_ui(cam, j, ui, remote):
    """把 UI 库放到相机 /tmp 下的新文件名。

    `cp` 在这条通道上偶发被误路由到 PC 本地临时目录（报 Windows 路径），
    所以做成「重试 + 尺寸校验」，任一次成功即可。
    """
    print("  write ui:", j.write_file(T_UI, ui))
    want = len(ui)
    for i in range(5):
        time.sleep(0.6 + i * 0.8)
        rc, out = sh(cam, "cp %s %s" % (T_UI, remote), timeout=30)
        ls = sh(cam, "ls -l %s 2>/dev/null" % remote, timeout=20)[1]
        if rc == 0 and (" %d " % want) in (" " + ls.replace("\t", " ") + " "):
            print("  cp OK（第 %d 次）" % (i + 1))
            return True
        print("  cp 第 %d 次失败 rc=%s %s" % (i + 1, rc, out.strip()[:90]))
        sh(cam, "ls /tmp/jiritsu > /dev/null", timeout=20)
    return False


def inject(cam, j, base, ui, pay, hook):
    hook_va = base + HOOK_OFF
    cave_va = base + CAVE_OFF

    print("[1/4] 上传并放置 UI 库")
    exists = sh(cam, "test -f %s && echo yes" % UI_REMOTE, timeout=20)[1].strip()
    if exists == "yes":
        raise SystemExit(
            "目标 %s 已存在：同名实例可能仍在运行，覆盖会让它的代码页被截断并崩溃。\n"
            "请改版本号重建（新的 LOOK_BUILD_TAG + 新文件名 + 新 payload 路径）。" % UI_REMOTE)
    if not put_ui(cam, j, ui, UI_REMOTE):
        raise SystemExit("UI 库拷贝失败，停止")
    rb = read_remote(cam, j, UI_REMOTE, len(ui))
    if rb is None or sha(rb) != sha(ui):
        raise SystemExit("UI 库回读哈希不一致，停止")
    print("  UI 回读 OK:", sha(rb))

    print("[2/4] 写 cave（688 B payload）")
    print("  write:", j.write_file(T_PAY, pay))
    rc, out = write_mem_file(cam, T_PAY, cave_va, 1, cave_va, len(pay))
    if rc != 0:
        raise SystemExit("cave dd 失败: %s" % out)
    rb_c = read_mem(cam, j, cave_va, 688)
    if rb_c is None or sha(rb_c) != sha(pay):
        raise SystemExit("cave 回读哈希不一致，停止")
    print("  cave 回读 OK:", sha(rb_c))

    print("[3/4] 写 hook（最后一步）")
    print("  清空 /tmp/u.log（只保留本次运行的字）")
    sh(cam, "rm -f /tmp/u.log", timeout=20)
    print("  write:", j.write_file(T_HOOK, hook))
    rc, out = write_mem_file(cam, T_HOOK, hook_va, 4, hook_va // 4)
    if rc != 0:
        raise SystemExit("hook dd 失败: %s" % out)
    rb_h = read_mem(cam, j, hook_va, 4)
    if rb_h != hook:
        raise SystemExit("hook 回读不一致: %s" % (rb_h.hex(" ") if rb_h else "读取失败"))
    print("  hook 回读 OK:", rb_h.hex(" "))

    print("[4/4] 清理临时文件")
    sh(cam, "rm -f %s %s %s %s" % (T_UI, T_PAY, T_HOOK, T_RB), timeout=30)
    print("  完成")
    print("\n请在相机上操作：长按 MENU 约 1 秒调出音效菜单 → 点第 2 行「LOOK滤镜」。")
    print("不需要单独点火：点这一下本身就是触摸事件，钩子顺带把浮层 UI 装上。")
    print("之后读 /tmp/u.log 看是否出现完整序列 abcjkl4 / defghim。")


def rollback(cam, j, base):
    print("回滚：恢复 hook、清 cave、删 UI 与日志")
    print("  write orig hook:", j.write_file(T_HOOK, HOOK_ORIG))
    rc, out = write_mem_file(cam, T_HOOK, base + HOOK_OFF, 4, (base + HOOK_OFF) // 4)
    print("  hook dd:", rc, out)
    zero = b"\0" * 688
    print("  write zero cave:", j.write_file(T_PAY, zero))
    rc, out = write_mem_file(cam, T_PAY, base + CAVE_OFF, 1, base + CAVE_OFF, len(zero))
    print("  cave dd:", rc, out)
    sh(cam, "rm -f %s %s %s %s %s /tmp/u.log /setting/zvc/att.log /setting/zvc/look-touch.log"
       % (T_UI, T_PAY, T_HOOK, T_RB, UI_REMOTE), timeout=40)
    h = read_mem(cam, j, base + HOOK_OFF, 4)
    c = read_mem(cam, j, base + CAVE_OFF, 688)
    print("hook now:", h.hex(" ") if h else "读取失败")
    print("cave now:", "全 0" if c and all(b == 0 for b in c) else "非零/读取失败")
    print("回滚完成")


def main():
    rollback_mode = "--rollback" in sys.argv
    allow_lut = "--allow-lut" in sys.argv
    if "--ver" in sys.argv:
        i = sys.argv.index("--ver")
        if i + 1 >= len(sys.argv):
            raise SystemExit("--ver 后面要跟版本号，例: --ver 32")
        apply_version(int(sys.argv[i + 1]))
    ui, pay, hook = verify_local()
    print("目标库: %s\n载荷  : %s" % (UI_REMOTE, os.path.basename(PAY_LOCAL)))
    cam = connect()
    j = cam.C()
    base = libobj_base(cam)
    print("libObj base = 0x%08X" % base)
    if rollback_mode:
        rollback(cam, j, base)
        return
    retire_old(cam, j, base)
    precheck(cam, j, base, allow_lut)
    inject(cam, j, base, ui, pay, hook)

    # 收尾自检：用 test -s 判断「存在且非空」。
    # 不要解析 ls -l 的列（"0 0 57344" 里的 " 0 " 会造成误报，踩过两次）。
    _rc, out = sh(cam, "test -s %s; echo RC=$?" % UI_REMOTE, timeout=30)
    txt = (out or "").strip()
    if "RC=0" not in txt:
        print("\n!!! 自检失败：%s 不存在或为空（%s）" % (UI_REMOTE, txt[:60]))
        raise SystemExit(2)
    print("自检通过：%s 已落盘且非空" % UI_REMOTE)


if __name__ == "__main__":
    main()
