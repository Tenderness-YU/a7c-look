import sys, hashlib
sys.path.insert(0,'deps'); sys.path.insert(0,'tools')
import a7c_compat
cam=a7c_compat.install(verbose=False); C=cam.C()
def sh(c,t=25):
    rc,o=cam.sh(c, timeout=t); return (o or '').strip()
print("UP:", sh("cat /proc/uptime").split()[0])
print("MODS:", ' '.join(sh("ls /tmp_bt/mods/*.mod 2>/dev/null").split()))
for name,tmp in [('/tmp/sfx.log','_d1'),('/tmp_bt/mods/shutter_sound.log','_d2')]:
    print("--", name, sh("ls -l %s 2>&1" % name)[:80])
    sh("cp %s /tmp/jiritsu/%s 2>/dev/null" % (name,tmp))
    try:
        st,d=C.read_file('/tmp/jiritsu/'+tmp); t=d.decode('latin1','replace').splitlines()
        print("  lines=%d tail:" % len(t)); print("   " + "\n   ".join(t[-30:]))
    except Exception as e: print("  read fail", e)
sh("cp /setting/a7c_boot/sfxdef.bin /tmp/jiritsu/_d3 2>/dev/null"); st,d=C.read_file('/tmp/jiritsu/_d3')
print("sfxdef len=%d sha=%s" % (len(d), hashlib.sha256(d).hexdigest()[:12]))
import os
# 清掉本次读取产生的临时文件
rc,o=sh("rm -f /tmp/jiritsu/_d1 /tmp/jiritsu/_d2 /tmp/jiritsu/_d3")
