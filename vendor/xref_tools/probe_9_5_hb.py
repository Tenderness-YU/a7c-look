#!/usr/bin/env python3
# probe_9_5_hb.py -- ⑨ 9-5 H-b 假说核验 · 离线静态搜（feat89 线 · 12-07）
#
# H-b 假说（impl-09 §机制两假说）：A7C 2.03 原生已有「回放显示对焦点」节点/代码，
# 只是隐藏/未开——若成立，⑨ 从「全链自实现」降为「开开关」。
# 侦察清单 §2.3 9-5 取证路径 = 本地静态（S 级）：
#   「CautionConfig 519 根/41,408 节点搜 Play*Disp*/AFPoint* 族 + viewU2 符号搜」
# 本工具 = 该取证路径的可执行判读工具 + 预期值表载体（判读规则见各 FINDING 段）。
#
# 数据源（全本地只读）：
#   1) menu-roots.json / menu-order.json   CautionConfig 519 根（含 group 分组）
#   2) CautionConfig.so.ORIG .symtab/.dynsym  全部 cmnViewSettingNode* 节点符号
#   3) viewUnified2.so / libObj.so .dynsym    回放链 + AFPoint 族符号
#   4) softskin_refs.tsv                     字符串引用表（日志串/提示串）
#
# 用法：python probe_9_5_hb.py  （退出码 0=跑完；判定见输出 H-b 评分段）
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
EXPORT = os.path.join(ROOT, "A7C-HANDOVER-2026-12-03-2108", "A7C-EXPORT-2026-12-02")
DATA = os.path.join(EXPORT, "project", "40-overlay", "data")
FWREFS = os.path.join(EXPORT, "firmware-refs")
TENPATCH = r"D:\Software\Opencode\A7C\10-patch"

MENU_ROOTS = os.path.join(DATA, "menu-roots.json")
MENU_ORDER = os.path.join(DATA, "menu-order.json")
CAUTION = os.path.join(FWREFS, "CautionConfig.so.ORIG")
VIEWU2 = os.path.join(TENPATCH, "viewUnified2.so")
LIBOBJ = os.path.join(TENPATCH, "libObj.so")
SOFTSKIN = os.path.join(FWREFS, "..", "project", "10-patch", "softskin_refs.tsv")
if not os.path.exists(SOFTSKIN):
    SOFTSKIN = os.path.join(TENPATCH, "softskin_refs.tsv")

# ---- 检索族（Play*Disp* / AFPoint*，含大小写与语义近邻） ----
PAT_AFPOINT = re.compile(r"(AFPoint|AfPoint|FocusPoint|AFPt|FocusPt|AFArea.*Point)", re.I)
PAT_PLAYDISP = re.compile(r"(Play\w*Disp|Disp\w*Play|Review\w*Disp|Disp\w*Review|Play\w*Info|Pb\w*Disp)", re.I)
PAT_MAKERNOTE = re.compile(r"(MakerNote|AFPointsUsed|0x2027|ExifOrient|editExifOrient)", re.I)
# 回放链已知锚（impl-09 §2.1 回放链锚点 [F]）——核验其在场性 + 新增邻近符号
PAT_PBCHAIN = re.compile(r"(getValidExif|execDisplayInfoUpdateProcess|SequencePinDeliverIndexPlay|"
                         r"EnterThumbnailPb|ReadThumbnail|PlayThumbnailPmp|execDmmFreeMainExif)", re.I)

FINDINGS = []   # (group, name, vma, size, note)


def load_syms(path):
    from elftools.elf.elffile import ELFFile
    out = {}
    with open(path, "rb") as f:
        e = ELFFile(f)
        for sec in e.iter_sections():
            if sec.header["sh_type"] in ("SHT_SYMTAB", "SHT_DYNSYM"):
                for sym in sec.iter_symbols():
                    if sym.name and sym.name not in out:
                        out[sym.name] = (sym["st_value"], sym["st_size"])
    return out


def scan_names(syms, pat, tag, name_filter=None, limit=40):
    hits = []
    for n, (v, s) in sorted(syms.items()):
        if name_filter and not name_filter(n):
            continue
        if pat.search(n):
            hits.append((tag, n, v, s))
    return hits[:limit], len(hits)


def section_title(t):
    print("\n" + "=" * 72)
    print(t)
    print("=" * 72)


def main():
    ok = True

    # ---------- 1) menu-roots.json：519 根 + group ----------
    section_title("1) CautionConfig 519 根（menu-roots.json）—— AFPoint/PlayDisp 族")
    roots = json.load(open(MENU_ROOTS, encoding="utf-8"))
    n_play = 0
    for r in roots.get("roots", []):
        if r.get("group") == "playback":
            n_play += 1
        if PAT_AFPOINT.search(r["name"]) or PAT_PLAYDISP.search(r["name"]):
            FINDINGS.append(("root", r["name"], r.get("value"), r.get("size"), r.get("group")))
    print("roots=%d  (group=playback: %d)" % (roots.get("count", -1), n_play))
    print("-- group=playback 23 根全列（相机窗口菜单地图）：")
    for r in roots.get("roots", []):
        if r.get("group") == "playback":
            print("   %-64s vma=0x%06X" % (r["name"], r["value"]))
    print("-- AFPoint/PlayDisp 族命中：")
    if FINDINGS:
        for tag, n, v, s, note in FINDINGS:
            print("   %-6s %-64s vma=%s size=%s group=%s" % (tag, n, hex(v) if v else "?", s, note))
    else:
        print("   （无）")

    # ---------- 2) menu-order.json 交叉 ----------
    section_title("2) menu-order.json 顺序表交叉")
    order = json.load(open(MENU_ORDER, encoding="utf-8"))
    ohits = [o for o in order.get("order", [])
             if PAT_AFPOINT.search(o["symbol"]) or PAT_PLAYDISP.search(o["symbol"])]
    print("order=%d  族命中=%d" % (order.get("count", -1), len(ohits)))
    for o in ohits:
        print("   idx=%-4d %s" % (o["idx"], o["symbol"]))

    # ---------- 3) CautionConfig 全节点符号 ----------
    section_title("3) CautionConfig.so 全 cmnViewSettingNode* 节点符号 —— AFPoint/PlayDisp 族")
    if not os.path.exists(CAUTION):
        print("[ERR] missing %s" % CAUTION)
        ok = False
    else:
        cs = load_syms(CAUTION)
        nodes = {n: v for n, v in cs.items() if n.startswith("cmnViewSettingNode")}
        print("节点符号总数=%d（侦察口径 41,408——比对用）" % len(nodes))
        for pat, label in ((PAT_AFPOINT, "AFPoint族"), (PAT_PLAYDISP, "PlayDisp族")):
            hits, total = scan_names(nodes, pat, "ccnode", limit=2500)
            print("-- %s 命中 %d（噪声=MyDial/自定义键指派居多）：" % (label, total))
            for tag, n, v, s in hits:
                print("   %-6s %-70s vma=0x%08X size=%d" % (tag, n, v, s))
                FINDINGS.append((label, n, v, s, "CautionConfig node"))
            if total == 0:
                print("   （无）")

        # 3b) 聚焦：H-b 直接目标 —— 显示语义的 AF 点节点 + PlaybackDisplay 全符号
        section_title("3b) 聚焦检索：显示语义 AF 点节点 / PlaybackDisplay 全符号")
        pat_disp_af = re.compile(r"(Disp|Display|Show|View|Review|Info)", re.I)
        hits = []
        for n, (v, s) in sorted(nodes.items()):
            tail = n[len("cmnViewSettingNode"):]   # 剥前缀防 cmnView【View】Setting 误配
            if PAT_AFPOINT.search(tail) and pat_disp_af.search(tail):
                hits.append((n, v, s))
        print("-- 名字（剥前缀后）同时含 AFPoint/FocusPoint 与 Disp/Show/View/Review/Info：%d" % len(hits))
        for n, v, s in hits:
            print("   %-72s vma=0x%08X size=%d" % (n, v, s))
        if not hits:
            print("   （无——『回放显示对焦点』字面节点未现身）")
        hits2 = [(n, v, s) for n, (v, s) in sorted(cs.items()) if "PlaybackDisplay" in n]
        print("-- CautionConfig 全符号（节点+property 等）含 PlaybackDisplay：%d" % len(hits2))
        for n, v, s in hits2:
            print("   %-72s vma=0x%08X size=%d" % (n, v, s))
        if not hits2:
            print("   （无——根之外的项在 property/子表，不在符号名）")

    # ---------- 4) viewU2 / libObj 符号 ----------
    section_title("4) viewU2 / libObj 符号 —— AFPoint 族 + 回放链锚 + MakerNote")
    for label, path in (("viewU2", VIEWU2), ("libObj", LIBOBJ)):
        if not os.path.exists(path):
            print("[ERR] missing %s" % path)
            ok = False
            continue
        syms = load_syms(path)
        print("-- %s dynsym/symtab=%d" % (label, len(syms)))
        for pat, plabel in ((PAT_AFPOINT, "AFPoint族"), (PAT_PBCHAIN, "回放链锚"),
                            (PAT_MAKERNOTE, "MakerNote族")):
            hits, total = scan_names(syms, pat, label)
            print("   %s 命中 %d：" % (plabel, total))
            for tag, n, v, s in hits:
                print("     %-6s %-68s vma=0x%08X size=%d" % (tag, n, v, s))
                FINDINGS.append((plabel, n, v, s, label))
            if total == 0:
                print("     （无）")

    # ---------- 5) 字符串引用 ----------
    section_title("5) softskin_refs.tsv 字符串 —— AFPoint / 显示对焦 提示串")
    if not os.path.exists(SOFTSKIN):
        print("[ERR] missing %s" % SOFTSKIN)
        ok = False
    else:
        pat = re.compile(r"(AFPoint|af_point|af point|FocusPoint|focus point|显示对焦)", re.I)
        n_hits = 0
        with open(SOFTSKIN, "r", encoding="utf-8", errors="replace") as f:
            for ln, line in enumerate(f, 1):
                if pat.search(line):
                    n_hits += 1
                    if n_hits <= 30:
                        print("   L%-7d %s" % (ln, line.rstrip()[:150]))
        print("   共 %d 行命中" % n_hits)

    # ---------- H-b 评分（预期值表 → 判定） ----------
    section_title("H-b 评分（判读规则：见 Stage1Beta-⑨-9-5操作单 判读表）")
    node_af = [x for x in FINDINGS if x[0] in ("AFPoint族",) and x[4] == "CautionConfig node"]
    root_af = [x for x in FINDINGS if x[0] == "root"]
    sym_af = [x for x in FINDINGS if x[0] in ("AFPoint族",) and x[4] in ("viewU2", "libObj")]
    pb = [x for x in FINDINGS if x[0] == "回放链锚"]
    print("CautionConfig AFPoint 族节点 : %d  → >0 则 H-b 静态面成立（有节点可开）" % len(node_af))
    print("519 根 AFPoint/PlayDisp 族   : %d  → >0 则设置树有落点" % len(root_af))
    print("viewU2/libObj AFPoint 族符号 : %d  → >0 则原生代码面存在（处理逻辑在）" % len(sym_af))
    print("回放链锚在场                 : %d  → 预期 7（impl-09 已 [F]）" % len(pb))
    print("判定留相机窗口操作单闭环：静态面三路（节点/根/符号）全 0 → H-b 不成立走 H-a；")
    print("任一 >0 → 按操作单 ⏳ 实机核验（节点可见性/开关行为/出片实测）。")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
