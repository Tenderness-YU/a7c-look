#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""drive_overlay.py — A7C QEMU 叠层 harness 主机驱动

在 WSL 内运行。流程：
  1. 用 overlay_agent（静态 ARM，兼 init）打包最小 initramfs（cpio.gz）；
  2. 以 a7c-qemu 同款 QEMU/内核/命令行启动虚拟相机（只读复用其工件，不改其文件）；
  3. 通过串口发命令（tap/swipe=触摸注入模拟，up/down/enter=按键注入），
     按 libuiobserve 同款 UI_CAPTURE_* 协议收帧，QMP pmemsave 逐段取物理页
     （与 camera.py 快照链同构），FNV 校验后 RGBA4444 解码存 PNG；
  4. 每帧附 OVL_STATE 状态回执 JSON，作为 R2 走查表记录。

用法: python3 drive_overlay.py --out <输出目录> --script <命令脚本> [--agent <二进制>]
命令脚本行:  'shot <label>' 取一帧存 PNG；其余行原样发给 agent
           （menu/back/enter/up/down/left/right/wheel_cw/wheel_ccw/page/
             tap X Y/swipe X1 Y1 X2 Y2/snapshot/state/quit），'#' 注释。
"""
import argparse, json, os, socket, struct, subprocess, sys, tempfile, threading, time
from pathlib import Path

QEMU_DEFAULT = os.path.expanduser("~/a7c-qemu/work/qemu-src/build-a7c/qemu-system-arm")
KERNEL_DEFAULT = os.path.expanduser("~/a7c-qemu/work/kbuild-ui/arch/arm/boot/Image")
PHYS_BASE = 0x28000000
FRAME_BYTES = 640 * 480 * 2


def fnv1a64(data):
    v = 0xCBF29CE484222325
    for b in data:
        v = ((v ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return f"{v:016x}"


class Qmp:
    def __init__(self, path):
        self.sock = socket.socket(socket.AF_UNIX)
        self.sock.settimeout(20)
        self.sock.connect(path)
        self.f = self.sock.makefile("rwb")
        # greeting 形如 {"QMP": {...}}——必须单独读一行校验（对齐 camera.py 口径）。
        # 不能用 _read()：它只认 return/error 应答，会越过 greeting 卡死在下一次
        # readline 直到 socket 超时（本工程实测：10/10 "timed out"）。
        greeting = self.f.readline()
        if not greeting or "QMP" not in json.loads(greeting):
            raise RuntimeError("missing QMP greeting")
        self.call("qmp_capabilities")

    def _read(self):
        while True:
            line = self.f.readline()
            if not line:
                raise RuntimeError("QMP closed")
            msg = json.loads(line)
            # 返回应答（return/error）与问候（QMP）；跳过异步事件 {"event": ...}
            if "return" in msg or "error" in msg or "QMP" in msg:
                return msg

    def call(self, name, args=None):
        self.f.write((json.dumps({"execute": name, "arguments": args or {}}) + "\n").encode())
        self.f.flush()
        msg = self._read()
        if "error" in msg:
            raise RuntimeError(msg["error"])
        return msg.get("return")

    def close(self):
        try:
            self.call("quit")
        except Exception:
            pass
        try:
            self.f.close()
            self.sock.close()
        except Exception:
            pass


class Driver:
    def __init__(self, out_dir, agent, qemu, kernel, attempt=1):
        self.out = Path(out_dir)
        self.out.mkdir(parents=True, exist_ok=True)
        self.tmp = Path(tempfile.mkdtemp(prefix="a7c-overlay-"))
        self.serial = (self.out / f"serial-attempt{attempt}.log").open("wb")
        self.frames = {}
        self.states = {}
        self.ready_q = []
        self.state_q = []
        self.lock = threading.Lock()
        self.frame_seq = 0
        self.panicked = False
        # 打包 initramfs：/init = agent（+ /pad 填充物）
        # 注：基线 ui.cpio.gz 为 ~106MB，其 QEMU 装载期宿主侧解压负载会把 guest
        # 启动竞态（a7c-qemu 内核 3.0.27-rt106 proc 初始化时序竞态）挪出坏窗口；
        # 小 initrd 高概率踩中该竞态（本工程实测 15/15 崩 vs 填充后通过）。
        # 以 100MB /pad 对齐装载负载时序——详见 docs/卡点-QEMU启动竞态.md。
        initrd_dir = self.tmp / "initrd"
        initrd_dir.mkdir()
        os.chmod(agent, 0o755)
        subprocess.run(["cp", str(agent), str(initrd_dir / "init")], check=True)
        with open(initrd_dir / "pad", "wb") as f:
            f.write(b"\0" * (100 * 1024 * 1024))
        with open(self.tmp / "init.cpio.gz", "wb") as f:
            p1 = subprocess.Popen(["find", ".", "-print0"],
                                  cwd=str(initrd_dir), stdout=subprocess.PIPE)
            p2 = subprocess.Popen(["cpio", "--null", "-o", "-H", "newc", "--quiet"],
                                  cwd=str(initrd_dir), stdin=p1.stdout, stdout=subprocess.PIPE)
            p3 = subprocess.Popen(["gzip", "-n", "-1"], stdin=p2.stdout, stdout=f)
            p1.stdout.close(); p2.stdout.close()
            p3.wait(); p2.wait(); p1.wait()
            if p3.returncode != 0:
                raise RuntimeError("initramfs pack failed")
        self.qmp_path = str(self.tmp / "qmp")
        self.proc = subprocess.Popen(
            [qemu, "-M", "a7c", "-cpu", "cortex-a9", "-smp", "1", "-m", "1024",
             "-kernel", kernel, "-initrd", str(self.tmp / "init.cpio.gz"),
             "-append", "console=ttyAM0,115200n8 cfg.uart=1 amba2.console=1 mem=1G@0 "
                        "memrsv=0x1A5E000@0x02E68000 memrsv=512M@0x20000000:uc rdinit=/init loglevel=8",
             "-nodefaults", "-nic", "none", "-display", "none", "-serial", "stdio",
             "-monitor", "none", "-no-reboot",
             "-qmp", f"unix:{self.qmp_path},server=on,wait=off"],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        self.reader = threading.Thread(target=self._read_log, daemon=True)
        self.reader.start()
        self.qmp = None

    def _read_log(self):
        buckets = {}
        metas = {}
        try:
            for raw in self.proc.stdout:
                self.serial.write(raw)
                self.serial.flush()
                line = raw.decode("utf-8", errors="replace")
                if ("Kernel panic" in line or "Unable to handle kernel" in line
                        or "Attempted to kill init" in line or "kernel BUG" in line):
                    with self.lock:
                        self.state_q.append({"verb": "guest.panic", "last_event": line.strip()[:120]})
                    self.panicked = True
                for prefix in ("UI_CAPTURE_META ", "UI_CAPTURE_PAGE ", "UI_CAPTURE_READY ",
                               "OVL_STATE "):
                    if prefix not in line:
                        continue
                    try:
                        item = json.loads(line.split(prefix, 1)[1].strip())
                    except Exception:
                        break
                    if prefix == "UI_CAPTURE_META ":
                        metas[item["frame"]] = item
                        buckets[item["frame"]] = []
                    elif prefix == "UI_CAPTURE_PAGE ":
                        buckets.setdefault(item["frame"], []).append(item)
                    elif prefix == "UI_CAPTURE_READY ":
                        with self.lock:
                            self.ready_q.append((metas.get(item["frame"]),
                                                 buckets.get(item["frame"], []), item))
                    else:
                        with self.lock:
                            self.state_q.append(item)
                    break
        except Exception as exc:  # noqa
            with self.lock:
                self.state_q.append({"verb": "driver.error", "last_event": str(exc)})

    def send(self, cmd):
        self.proc.stdin.write((cmd + "\n").encode())
        self.proc.stdin.flush()

    def wait_state(self, timeout=30):
        deadline = time.time() + timeout
        with self.lock:
            if self.state_q:
                return self.state_q.pop(0)
        while time.time() < deadline:
            with self.lock:
                if self.state_q:
                    return self.state_q.pop(0)
            time.sleep(0.05)
        return {"verb": "timeout"}

    def wait_frame(self, timeout=60):
        deadline = time.time() + timeout
        while time.time() < deadline:
            if self.panicked:
                raise RuntimeError("guest kernel panic during boot (known race)")
            with self.lock:
                if self.ready_q:
                    return self.ready_q.pop(0)
            time.sleep(0.05)
        raise TimeoutError("no UI_CAPTURE_READY frame")

    def snapshot(self, label):
        with self.lock:
            self.state_q.clear()
            # 丢弃动作帧（tap/back/... 每条命令都会 publish）滞留的 ready 条目，
            # 确保本次 wait_frame 配对的是 "snapshot" 命令自己发布的帧，
            # 否则 pmemsave 抓到的是当前帧而 META/指纹来自旧帧 → fingerprint mismatch
            self.ready_q.clear()
        self.send("snapshot")
        meta, pages, ready = self.wait_frame()
        st = self.wait_state(timeout=20)   # snapshot 命令的 OVL_STATE 回执
        pages = sorted(pages, key=lambda p: p["index"])
        # 协议一致性（与 capture-menu.validate_segments 同口径）
        assert meta and meta["width"] == 640 and meta["height"] == 480
        assert meta["format"] == 1 and meta["bpp"] == 2 and meta["stride"] == 1280
        assert meta["byte_length"] == FRAME_BYTES
        assert 1 <= meta["segments"] <= 151
        assert 0x20000000 <= meta["source_physical"] <= 0x40000000 - FRAME_BYTES
        assert len(pages) == meta["segments"] and ready["segments"] == meta["segments"]
        offset = 0
        for i, p in enumerate(pages):
            assert p["index"] == i and p["capture_offset"] == offset
            assert 0 < p["length"] <= 4096
            assert (p["physical"] & 4095) + p["length"] <= 4096
            offset += p["length"]
        assert offset == FRAME_BYTES
        if self.qmp is None:
            self.qmp = Qmp(self.qmp_path)
        self.qmp.call("stop")
        data = bytearray()
        try:
            for p in pages:
                part = self.tmp / f"seg-{p['index']}.bin"
                self.qmp.call("pmemsave", {"val": p["physical"], "size": p["length"],
                                           "filename": str(part)})
                block = part.read_bytes()
                assert len(block) == p["length"], "truncated pmemsave"
                data.extend(block)
        finally:
            self.qmp.call("cont")
        assert len(data) == FRAME_BYTES
        fp = fnv1a64(data)
        assert fp == meta["fingerprint_fnv1a64"], "fingerprint mismatch"
        from PIL import Image
        rgba = bytearray(FRAME_BYTES * 2)
        for o in range(0, FRAME_BYTES, 2):
            word = data[o] | data[o + 1] << 8
            rgba[o * 2:o * 2 + 4] = bytes(((word >> 12) * 17, ((word >> 8) & 15) * 17,
                                           ((word >> 4) & 15) * 17, (word & 15) * 17))
        img = Image.frombytes("RGBA", (640, 480), bytes(rgba))
        bg = Image.new("RGBA", img.size, (0, 0, 0, 255))
        bg.alpha_composite(img)
        png = self.out / f"{label}.png"
        bg.convert("RGB").save(png)
        (self.out / f"{label}.json").write_text(json.dumps(
            {"label": label, "meta": meta, "fingerprint_ok": True,
             "png": str(png), "state": st}, ensure_ascii=False, indent=2))
        self.frame_seq += 1
        print(f"[shot] {label} -> {png}", flush=True)
        return png

    def close(self):
        if self.qmp:
            self.qmp.close()
        try:
            self.send("quit")
        except Exception:
            pass
        try:
            self.proc.stdin.close()
        except Exception:
            pass
        try:
            self.proc.wait(timeout=20)
        except Exception:
            self.proc.kill()
        self.serial.close()
        (self.out / "run.json").write_text(json.dumps(
            {"qemu_exit_code": self.proc.poll(), "out": str(self.out),
             "frames": self.frame_seq}, indent=2))


def run_session(args, attempt):
    drv = Driver(args.out, args.agent, args.qemu, args.kernel, attempt)
    try:
        # 等 agent 就绪
        drv.wait_frame(timeout=240)
        print("[driver] agent boot frame received")
        for raw in open(args.script, encoding="utf-8"):
            line = raw.strip()
            if not line or line.startswith("#"):
                continue
            if line.startswith("shot "):
                drv.snapshot(line.split(None, 1)[1])
                continue
            if line.startswith("sleep "):
                time.sleep(float(line.split()[1]))
                continue
            if line == "quit":
                # init 退出 → 内核 "Attempted to kill init" panic 是本 harness 的正常
                # 收尾（agent 兼 init），不算失败：跳过 panic 检查，直接结束本轮。
                drv.send("quit")
                break
            if line == "quit":
                # 会话正常收尾：agent 退出后内核 "Attempted to kill init" 属预期
                # 现象，不当作 guest panic，不重试
                drv.send("quit")
                break
            with drv.lock:
                drv.state_q.clear()
            drv.send(line)
            st = drv.wait_state()
            if drv.panicked:
                raise RuntimeError("guest panic during command: " + line)
            print(f"[cmd] {line} -> {st.get('verb')} | {st.get('last_event')}", flush=True)
    finally:
        drv.close()
    print("[driver] done")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--script", required=True)
    ap.add_argument("--agent", default=str(Path(__file__).resolve().parent.parent /
                                          "build" / "agent" / "overlay_agent"))
    ap.add_argument("--qemu", default=QEMU_DEFAULT)
    ap.add_argument("--kernel", default=KERNEL_DEFAULT)
    ap.add_argument("--attempts", type=int, default=10,
                    help="guest 内核启动竞态重试次数（a7c-qemu 已知时序竞态）")
    args = ap.parse_args()

    last_exc = None
    for attempt in range(1, args.attempts + 1):
        try:
            print(f"[driver] === attempt {attempt}/{args.attempts} ===", flush=True)
            run_session(args, attempt)
            return
        except Exception as exc:  # noqa
            last_exc = exc
            print(f"[driver] attempt {attempt} failed: {exc}", flush=True)
            import traceback; traceback.print_exc()
            time.sleep(3)
    raise SystemExit(f"all {args.attempts} attempts failed: {last_exc}")


if __name__ == "__main__":
    main()
