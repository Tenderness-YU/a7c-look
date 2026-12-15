import sys
sys.path.insert(0,'deps'); sys.path.insert(0,'tools')
import a7c_compat
cam=a7c_compat.install(verbose=False)
CMDS=[
 ("UPTIME","cat /proc/uptime"),
 ("JIRITSU","ls -la /tmp/jiritsu"),
 ("TMP","ls -la /tmp"),
 ("BT_MODS","ls -la /tmp_bt/mods"),
 ("A7C_BOOT","ls -la /setting/a7c_boot"),
 ("SFXLOG","cat /tmp/sfx.log"),
 ("SSLOG","cat /tmp_bt/mods/shutter_sound.log"),
 ("LOADER","cat /tmp_bt/mods/mod_loader.log"),
]
for tag,c in CMDS:
    try:
        r=cam.sh(c, timeout=25)
        rc,o=r if isinstance(r,tuple) else (None,r)
        print("\n== %s ==\n%s" % (tag,(o or '')[:2500]))
    except Exception as e:
        print("\n== %s == ERR %s" % (tag,str(e)[:100]))
