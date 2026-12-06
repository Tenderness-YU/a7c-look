# -*- coding: utf-8 -*-
"""清理相机 /tmp 里堆积的旧浮层库，只保留最新的几个。"""
import re
import sys

sys.path.insert(0, "deps")
import a7c_compat  # noqa: E402

KEEP = 3          # 保留版本号最大的几个（当前在跑的一定在里面）


def main():
    cam = a7c_compat.install(verbose=False)
    rc, out = cam.sh("ls -l /tmp/a7c-look-ui*.so", timeout=90)
    files = []
    for ln in (out or "").splitlines():
        f = ln.split()
        if len(f) < 6 or not f[0].startswith("-"):
            continue
        name = f[-1].rsplit("/", 1)[-1]
        m = re.search(r"ui(\d+)\.so$", name)
        if not m:
            continue
        try:
            size = int(f[4])
        except ValueError:
            size = 0
        files.append((int(m.group(1)), name, size))

    if not files:
        print("没找到 a7c-look-ui*.so")
        return 0

    files.sort()
    keep = files[-KEEP:]
    drop = files[:-KEEP]
    total = sum(s for _, _, s in drop)
    print("共 %d 个，保留 %d 个，删除 %d 个，释放约 %.1f MB"
          % (len(files), len(keep), len(drop), total / 1024.0 / 1024.0))
    print("保留：%s" % ", ".join(n for _, n, _ in keep))

    BATCH = 40
    for i in range(0, len(drop), BATCH):
        chunk = drop[i:i + BATCH]
        cmd = "rm -f " + " ".join("/tmp/" + n for _, n, _ in chunk)
        rc, out = cam.sh(cmd, timeout=90)
        print("  批 %d：%d 个  rc=%s %s"
              % (i // BATCH + 1, len(chunk), rc, (out or "").strip()[:60]))

    rc, out = cam.sh("ls /tmp/a7c-look-ui*.so", timeout=90)
    left = [x for x in (out or "").split() if x.endswith(".so")]
    print("剩余 %d 个：%s" % (len(left), " ".join(x.rsplit("/", 1)[-1] for x in left)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
