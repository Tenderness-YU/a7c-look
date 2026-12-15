import struct, sys

def parse(p, label):
    d = open(p, 'rb').read()
    m, v, flags, name, clen, cks, bss, onoff, offoff, nh = struct.unpack_from('<III32s6I', d, 0)
    print("\n%s len=%d flags=0x%x name=%r clen=%d bss=%d on=0x%x off=0x%x hooks=%d" % (
        label, len(d), flags, name.split(b'\0')[0], clen, bss, onoff, offoff, nh))
    off = 68
    for i in range(nh):
        t, ln, fix = struct.unpack_from('<IBB', d, off)
        orig = d[off + 8:off + 8 + ln]
        print("  hook[%d] target=0x%08X len=%d orig=%s" % (i, t, ln, orig.hex()))
        off += 40

parse("out/MenuTouchFull_v354_203.mod", "NEW v3.5.4 2.03")
parse("artifacts/sd/mods/MenuTouchFull.mod", "OURS old 5104")
