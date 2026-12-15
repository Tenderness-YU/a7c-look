import sys
sys.path.insert(0,'deps'); sys.path.insert(0,'tools')
import a7c_compat
cam=a7c_compat.install(verbose=False)
CMDS = [
 ("BOOTLOG", "cat /tmp_bt/mlv2/a7c_boot.log 2>&1"),
 ("PRELOAD", "cat /etc/ld.so.preload 2>&1"),
 ("DF", "df 2>&1"),
 ("JSUM", "ls -l /tmp/jiritsu 2>&1 | awk '{s+=$5; n++} END {print \"files=\" n \" bytes=\" s}'"),
 ("SD?", "ls -l /dev/mmc* 2>&1; cat /tmp_bt/mlv2/sd-fsys-sync 2>&1"),
 ("SFDEF", "md5sum /setting/a7c_boot/sfxdef.bin 2>&1"),
 ("MENU_TMP", "ls -l /tmp_bt/mods /tmp_bt/mlv2 2>&1"),
]
for tag,c in CMDS:
    try:
        rc,o=cam.sh(c, timeout=30)
        print("\n== %s ==\n%s" % (tag,(o or '')[:1200]))
    except Exception as e:
        print("\n== %s == ERR %s" % (tag,str(e)[:80]))
