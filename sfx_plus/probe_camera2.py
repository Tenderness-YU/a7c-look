import sys
sys.path.insert(0,'deps'); sys.path.insert(0,'tools')
import a7c_compat
cam=a7c_compat.install(verbose=False)
CMDS = [
 ("PRELOAD", "cat -A /etc/ld.so.preload 2>&1"),
 ("TMP", "ls -la /tmp 2>&1"),
 ("TMP_JIRITSU_ALL", "ls -la /tmp/jiritsu 2>&1"),
 ("TMP_BT_ALL", "ls -la /tmp_bt /tmp_bt/mods /tmp_bt/mlv2 2>&1"),
 ("MOUNTS", "cat /proc/mounts 2>&1"),
 ("MNT", "ls -la /mnt 2>&1"),
 ("DU", "du -sh /tmp /tmp/jiritsu /setting /setting/a7c_boot 2>&1"),
 ("BOOTGUARD", "cat /setting/a7c_boot/boot.guard 2>&1"),
]
for tag,c in CMDS:
    try:
        rc,o=cam.sh(c, timeout=30)
        print("\n===== %s =====\n%s" % (tag,(o or '')[:6000]))
    except Exception as e:
        print("\n===== %s ===== ERR %s" % (tag,str(e)[:80]))
