import sys
sys.path.insert(0,'deps'); sys.path.insert(0,'tools')
import a7c_compat
cam=a7c_compat.install(verbose=False)
rc,o=cam.sh("rm -f /tmp/jiritsu/_* /tmp/jiritsu/out.txt /tmp/sfx.log /tmp/lp_scan.log; echo rc=$?", timeout=30)
print("RM:", (o or '').strip())
for tag,c in [("TMP_JIRITSU","ls -la /tmp/jiritsu 2>&1"),
              ("TMP","ls -la /tmp 2>&1"),
              ("TMP_BT_MODS","ls -la /tmp_bt/mods 2>&1"),
              ("A7C_BOOT","ls -la /setting/a7c_boot 2>&1")]:
    rc,o=cam.sh(c, timeout=30)
    print("\n== %s ==\n%s" % (tag,(o or '')[:3000]))
