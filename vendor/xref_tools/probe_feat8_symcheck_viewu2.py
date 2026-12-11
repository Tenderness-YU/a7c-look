# tmp: verify viewU2 feed symbol
from elftools.elf.elffile import ELFFile
path = r"D:\Software\Opencode\A7C\10-patch\viewUnified2.so"
with open(path, "rb") as f:
    e = ELFFile(f)
    dyn = {}
    for sec in e.iter_sections():
        if sec.header["sh_type"] == "SHT_DYNSYM":
            for sym in sec.iter_symbols():
                if sym.name:
                    dyn[sym.name] = (sym["st_value"], sym["st_size"])
print("viewU2 dynsym count:", len(dyn))
for w in ["_ZN24CmnViewModelWrpHistogram12setHistogramEib",
          "_ZN18CmnShootingInfoMgr17isWidgetAvailableEi"]:
    if w in dyn:
        v, s = dyn[w]
        print("OK   %-58s vma=0x%08X size=%d" % (w, v, s))
    else:
        print("MISS %-58s" % w)
