# tmp: verify feat8 dynsym names against local libObj.so (self-read discipline)
from elftools.elf.elffile import ELFFile

WANT = [
    "_ZN2ux4core2ID5genIDEPKc",
    "_ZN2ux6wgtsys12WidgetSystem11createLayerERKNS_4core2IDE",
    "_ZN2ux6wgtsys5Layer9setActiveEb",
    "_ZN2ux6wgtsys5Layer8setClearEb",
    "_ZN2ux6wgtsys9LayerBase8moveLastEv",
    "_ZN2ux6wgtsys6Widget10setLayerIDERKNS_4core2IDE",
    "_ZN2ux6wgtsys6Widget11setLocalPosERKNS_4core7Vector2E",
    "_ZN2ux6wgtsys12WidgetSystem15sys_getInstanceEv",
    "_ZNK2ux6wgtsys12WidgetSystem8getLayerERKNS_4core2IDE",
    "_ZN2ux6wgtsys10WidgetBase10setAnimateEb",
    "_ZN2ux6wgtsys10WidgetBase9onAnimateEv",
    "_ZN9GEN_PanelC1Ev",
    "_ZN9GEN_Panel7setSizeEff",
    "_ZN9GEN_Panel14setColorDirectERKN6stella6CColorE",
    "_ZN9GEN_LabelC1Ev",
    "_ZN9GEN_Label7setSizeEff",
    "_ZN9GEN_Label13setTextDirectEPKc",
    "_ZN9GEN_Label7setFontEj",
    "_ZN13GEN_HistogramC1Ev",
    "_ZN13GEN_HistogramD1Ev",
    "_ZN13GEN_Histogram7setSizeEff",
    "_ZN13GEN_Histogram12setHistoSizeEt",
    "_ZN13GEN_Histogram12setMaxHeightEt",
    "_ZN13GEN_Histogram16setTopPercentageEt",
    "_ZN13GEN_Histogram19setBackGroundMarginEtttt",
    "_ZN13GEN_Histogram11setBarColorEj",
    "_ZN13GEN_Histogram12updateSpriteEfPt",
    "_ZN24CmnViewModelWrpHistogram12setHistogramEib",
    "ModelHistogramToInstance",
    "_ZN12InputService23startDigitalLevelNotifyEv",
    "_ZN12InputService22stopDigitalLevelNotifyEv",
    "_ZN12InputService30startOrientationRollNotify_newEv",
    "_ZN12InputService25stopOrientationRollNotifyEv",
    "_ZN12InputService26startOrientationRollNotifyEv",
]
path = r"D:\Software\Opencode\A7C\10-patch\libObj.so"
with open(path, "rb") as f:
    e = ELFFile(f)
    dyn = {}
    for sec in e.iter_sections():
        if sec.header["sh_type"] == "SHT_DYNSYM":
            for sym in sec.iter_symbols():
                if sym.name:
                    dyn[sym.name] = (sym["st_value"], sym["st_size"])
print("libObj.so dynsym count:", len(dyn))
miss = 0
for w in WANT:
    if w in dyn:
        v, s = dyn[w]
        print("OK   %-58s vma=0x%08X size=%d" % (w, v, s))
    else:
        print("MISS %-58s" % w)
        miss += 1
print("miss =", miss)
