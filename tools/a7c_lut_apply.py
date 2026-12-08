#!/usr/bin/env python3
"""a7c_lut_apply.py - 把 bundle 灌进相机 zvc_fl4 并选中某一档。

流程：
  1. 上传 lut_load（ARM ELF）与 bundle 到 /setting/zvc
  2. 写一份清单 a7c_looks.txt（给浮层列表读，格式 "槽<TAB>名字"）
  3. 模块没加载就 insmod
  4. 跑 lut_load，整批灌入并切到指定档

**重要**：内核 catalog 是一次性事务，一旦提交（例如跑过 zvc_all_sel1.elf）
就封存，再灌返回 -16，只能重启相机。所以本工具要在冷启动后、别的 loader
之前跑。

用法：
    python tools/a7c_lut_apply.py --bundle work/lut_out/a7c_teal.bin --pick 0
    python tools/a7c_lut_apply.py --bundle ... --pick 1 --base 0
    python tools/a7c_lut_apply.py --status          # 只看当前状态
"""
import argparse
import hashlib
import os
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "deps"))
import a7c_compat  # noqa: E402

REMOTE = "/setting/zvc"
LOADER = os.path.join(ROOT, "payloads", "lut_load")
KO = os.path.join(ROOT, "kmod", "zvc_fl4_203.ko")
REMOTE_LOADER = REMOTE + "/lut_load"
REMOTE_BUNDLE = REMOTE + "/a7c_looks.bin"
REMOTE_MANIFEST = REMOTE + "/a7c_looks.txt"
TMP = "/tmp/jiritsu/_lutup.bin"

HEADER = 20
ENTRY_V2 = 2204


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


def sh(cam, cmd, timeout=90):
    return cam.sh(cmd, timeout=timeout)


def put(cam, j, local, remote, mode=None):
    data = open(local, "rb").read()
    print("  write %-34s %d B" % (remote, len(data)))
    st, _ = j.write_file(TMP, data)
    if st != 0:
        raise SystemExit("写入暂存失败: " + remote)
    # 干净机身上 /setting/zvc 可能不存在（第一次装），cp 会直接报 No such file or directory
    d = remote.rsplit("/", 1)[0]
    if d:
        sh(cam, "mkdir -p %s" % d, timeout=30)
    rc, out = sh(cam, "mkdir -p %s; cp %s %s; rm -f %s" % (d, TMP, remote, TMP))
    if rc != 0:
        raise SystemExit("cp 失败 %s: %s" % (remote, out.strip()[:120]))
    if mode:
        sh(cam, "chmod %s %s" % (mode, remote), timeout=30)
    return data


def read_bundle(local):
    d = open(local, "rb").read()
    if len(d) < HEADER + 4 or d[:8] != b"ZVLOOK01":
        raise SystemExit("不是 ZVLOOK01 bundle: " + local)
    version, count, stride = struct.unpack_from("<III", d, 8)
    if version != 2 or stride != ENTRY_V2:
        raise SystemExit("只支持 v2 bundle（version=%d stride=%d）" % (version, stride))
    if len(d) != HEADER + count * stride + 4:
        raise SystemExit("bundle 尺寸与头部不符")
    looks = []
    for i in range(count):
        e = d[HEADER + i * stride: HEADER + (i + 1) * stride]
        lid = e[:32].split(b"\0")[0].decode("ascii", "replace")
        name = e[32:96].split(b"\0")[0].decode("utf-8", "replace")
        looks.append((i, lid, name))
    return d, looks


def status(cam):
    print("模块:", sh(cam, "grep -i zvc /proc/modules", timeout=25)[1].strip() or "(未加载)")
    print("look.conf:", sh(cam, "cat %s/look.conf 2>/dev/null" % REMOTE, timeout=25)[1].strip() or "(无)")
    print("清单:", sh(cam, "cat %s 2>/dev/null" % REMOTE_MANIFEST, timeout=25)[1].strip() or "(无)")
    print("uptime:", sh(cam, "cat /proc/uptime", timeout=25)[1].strip())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bundle", help="本地 bundle 路径")
    ap.add_argument("--pick", type=int, default=0, help="灌完切到第几档（0 起）")
    ap.add_argument("--base", type=int, default=0, help="起始槽（0 起，默认 0）")
    ap.add_argument("--status", action="store_true")
    ap.add_argument("--no-insmod", action="store_true")
    args = ap.parse_args()

    cam = connect()
    j = cam.C()

    if args.status or not args.bundle:
        status(cam)
        return 0

    data, looks = read_bundle(args.bundle)
    print("[bundle] %s  %d B  %d 档" % (os.path.basename(args.bundle), len(data), len(looks)))
    for i, lid, name in looks:
        print("   %d  %-16s %s" % (i, lid, name))
    if not 0 <= args.pick < len(looks):
        raise SystemExit("--pick 超出范围")

    # 快通道：模块已加载且 catalog digest 与本地一致 -> 什么都不用做
    import struct as _st
    want = "%08x" % _st.unpack("<I", data[-4:])[0]
    rc, out = sh(cam, "echo D=$(cat %s/a7c_digest 2>/dev/null); grep -c zvc_fl4 /proc/modules"
                 % REMOTE, timeout=25)
    have, loaded = "", False
    for line in (out or "").splitlines():
        line = line.strip()
        if line.startswith("D="):
            have = line[2:].strip().lower()
        elif line.isdigit():
            loaded = int(line) >= 1
    if (not args.no_insmod) and loaded and have == want:
        print("  [快通道] zvc_fl4 已加载且 digest=%s 与本地一致，跳过上传与灌装" % want)
        return 0

    print("\n[1/4] 上传 loader 与 bundle")
    put(cam, j, LOADER, REMOTE_LOADER, mode="755")
    put(cam, j, args.bundle, REMOTE_BUNDLE)

    print("\n[2/4] 写清单")
    man = "\n".join("%d\t%s" % (args.base + i, name) for i, _lid, name in looks) + "\n"
    st, _ = j.write_file(TMP, man.encode("utf-8"))
    rc, _ = sh(cam, "cp %s %s" % (TMP, REMOTE_MANIFEST))
    sh(cam, "rm -f " + TMP, timeout=30)
    print("  %s rc=%s" % (REMOTE_MANIFEST, rc))
    print("  " + man.replace("\n", " | "))

    print("\n[3/4] 确认内核模块")
    mods = sh(cam, "grep -i zvc /proc/modules", timeout=25)[1].strip()
    if "zvc_fl4" in mods:
        print("  已加载:", mods)
    elif args.no_insmod:
        print("  未加载，按 --no-insmod 跳过")
        return 4
    else:
        put(cam, j, KO, REMOTE + "/zvc_fl4_203.ko", mode="644")
        rc, out = sh(cam, "a=ins;b=mod;$a$b %s/zvc_fl4_203.ko 2>&1" % REMOTE)
        print("  insmod rc=%s %s" % (rc, out.strip()[:120]))
        mods = sh(cam, "grep -i zvc /proc/modules", timeout=25)[1].strip()
        print("  现在:", mods or "(仍无)")
        if "zvc_fl4" not in mods:
            raise SystemExit("insmod 失败")

    print("\n[4/4] 灌入并选中第 %d 档" % args.pick)
    rc, out = sh(cam, "%s %s %d %d 2>&1" % (REMOTE_LOADER, REMOTE_BUNDLE, args.base, args.pick))
    print(out.strip())
    print("  exit=%s" % rc)

    if rc == 0:
        # 记下当前 catalog 的 digest：浮层从 SD 热导入时需要它作为 HOT_BEGIN 的
        # 旧 digest 参数，否则会误判 catalog 为空而去走一次性冷事务。
        import struct
        digest = struct.unpack("<I", data[-4:])[0]
        hexs = ("%08x\n" % digest).encode("ascii")
        st, _ = j.write_file(TMP, hexs)
        rc2, _ = sh(cam, "cp %s %s/a7c_digest" % (TMP, REMOTE))
        print("  digest=%08x 写入 rc=%s" % (digest, rc2))
        sh(cam, "rm -f " + TMP)
    return 0 if rc == 0 else 5


if __name__ == "__main__":
    raise SystemExit(main())
