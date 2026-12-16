import struct, sys, os

def parse_segments(d):
    assert d[:2]==b'\xff\xd8', "not jpeg"
    i=2; segs=[]  # (marker, start, end) where start points at ff
    while i < len(d):
        if d[i]!=0xFF: raise ValueError("desc sync @%d"%i)
        j=i
        while j<len(d) and d[j]==0xFF: j+=1
        m=d[j]
        if m==0xD9: break
        ln=struct.unpack('>H', d[j+1:j+3])[0]
        end=j+1+ln
        if m==0xDA:  # SOS: copy to end
            segs.append((m,i,len(d))); i=len(d); break
        segs.append((m,i,end)); i=end
    return segs

def fix(src, dst):
    d=open(src,'rb').read(); segs=parse_segments(d)
    exif=None; xmp=None; rest=[]
    for (m,s,e) in segs:
        data=d[s:e]
        if m==0xE1 and data[4:10]==b'Exif\x00\x00': exif=data
        elif m==0xE1 and data[4:9]==b'http': xmp=data
        else: rest.append(data)
    out=bytearray(b'\xff\xd8')
    if exif: out+=exif
    if xmp: out+=xmp
    for seg in rest: out+=seg
    out+=b'\xff\xd9'
    open(dst,'wb').write(out)
    return len(d),len(out)

for a,b in [("LDY08313.JPG","LDY08316.JPG"),("LDY08314.JPG","LDY08317.JPG"),("LDY08315.JPG","LDY08318.JPG")]:
    s="H:/CROP/"+a; t="H:/DCIM/10161216/"+b
    n1,n2=fix(s,t); print("%s -> %s  %d -> %d B" % (a,b,n1,n2))
