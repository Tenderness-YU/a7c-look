import sys, os, time
sys.path.insert(0, 'deps'); sys.path.insert(0, 'tools')

def connect():
    import a7c_compat
    return a7c_compat.install(verbose=False)

cam = connect()
print("connected; uptime =", cam.sh('cat /proc/uptime', timeout=20)[1].strip())

CMDS = [
 ("PRELOAD", "cat /etc/ld.so.preload 2>&1 | od -c | head -3"),
 ("ROOT", "ls -la / 2>&1"),
 ("SETTING", "ls -la /setting 2>&1"),
 ("A7C_BOOT", "ls -la /setting/a7c_boot 2>&1"),
 ("TMP", "ls -la /tmp 2>&1 | head -60"),
 ("TMP_BT", "ls -la /tmp_bt 2>&1"),
 ("TMP_BT_MODS", "ls -la /tmp_bt/mods 2>&1"),
 ("TMP_JIRITSU", "ls -la /tmp/jiritsu 2>&1"),
 ("MNT", "ls -la /mnt /media /media/sd* 2>&1 | head -20"),
 ("DF", "df -h 2>&1 | head -12"),
 ("PROC_MODS", "lsmod 2>/dev/null | head; cat /proc/modules 2>/dev/null | awk '{print $1}' | tr '\\n' ' '"),
]
for tag, c in CMDS:
    try:
        rc, o = cam.sh(c, timeout=25)
        print("\n===== %s =====\n%s" % (tag, (o or '')[:1500]))
    except Exception as e:
        print("\n===== %s ===== ERR %s" % (tag, str(e)[:80]))
