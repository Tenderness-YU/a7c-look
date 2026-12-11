#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""ev_event_recon.py — ⑩ EV 波轮事件流静态结构侦察（零相机、只读本地 2.03）

任务 C1/C2 支撑脚本：
  1. Event 构造器/EventManager::push 反汇编确认 id 字段流（fb 线锚点）；
  2. 名字→id 表（.data 0x0145164C，600 条）id 值域分布分析（取值范围/生成机制推断）；
  3. 输入通路锚点复核（inner1/setKeyInh/事件构造——impl-10 已勘，本脚本出证据快照）。

红线：只读；不写相机；不猜 id——分布结论标证据等级。
"""
from __future__ import annotations

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from scan_param_write import DEFAULT_LIB, off_of, sections, sig12

# fb 线 2.03 锚点（Stage1Beta-⑯对焦包围偏移表-2026-12-06.md）[F]
FB_EVENT_CTOR = 0x008A02E9       # Event::Event(ulong id, uchar, uchar) Thumb
FB_EVENT_PUSH = 0x008A1895       # EventManager::push(Event*, bool) Thumb
FB_G_PEVTMGR = 0x0148D210        # *g_pEvtMgr
FB_ADDPARAM = 0x0112B95          # Event::addParameter（旁证，kb 线更正注记）
FB_OBJMSG_CTOR = 0x0010B304      # MWF::ObjMsg::ObjMsg(uint,uint)

# impl-10 2.03 FACT
NAME_ID_TABLE_VA = 0x0145164C    # {str_ptr, id} 步长 8，600 条
NAME_ID_COUNT = 600
INNER1 = 0x0011F9EC
SETKEYINH = 0x00122A90
EV_CTOR = 0x00122A14             # setKeyInh 内事件构造
KEY_POS_MODE_DIAL = 0x7026       # 禁滤红线


def load_name_id_table(d, secs):
    """读 600 条 {str_ptr, id}。"""
    fo = None
    for s in secs:
        if s["type"] in (1, 8) and s["addr"] and s["addr"] <= NAME_ID_TABLE_VA < s["addr"] + s["size"]:
            fo = s["off"] + (NAME_ID_TABLE_VA - s["addr"])
            break
    if fo is None:
        print("[!] 名字→id 表 VA 未落到可寻址节")
        return []
    rows = []
    for i in range(NAME_ID_COUNT):
        str_ptr, idv = struct.unpack_from("<II", d, fo + i * 8)
        # str_ptr 是 VA，换算文件偏移取名
        name = "?"
        for s in secs:
            if s["type"] in (1, 8) and s["addr"] and s["addr"] <= str_ptr < s["addr"] + s["size"]:
                nfo = s["off"] + (str_ptr - s["addr"])
                if 0 <= nfo < len(d) and 32 <= d[nfo] < 127:
                    e = d.find(b"\0", nfo)
                    name = d[nfo:e][:48].decode("latin-1", "replace")
                break
        rows.append((name, idv))
    return rows


def id_space_analysis(rows):
    print("\n## 2. 事件 id 取值空间分布（名字→id 表 600 条）")
    ids = [r[1] for r in rows]
    print("  样本数=%d  min=0x%08X  max=0x%08X" % (len(ids), min(ids), max(ids)))
    # 按高字节（类）分桶
    buckets = {}
    for name, idv in rows:
        top = idv >> 24
        buckets.setdefault(top, []).append((name, idv))
    print("  按最高字节分类（生成机制推断的分族证据）:")
    for top in sorted(buckets):
        lst = buckets[top]
        sample = ", ".join("%s=0x%X" % (n.replace("KEY_", "")[:22], v) for n, v in lst[:4])
        print("    0x%02X______  %3d 条 | %s%s"
              % (top, len(lst), sample, " ..." if len(lst) > 4 else ""))
    # 低 16 位集中度（步进 id 模式）
    lo16 = [idv & 0xFFFF for _, idv in rows]
    print("  低16位: 唯一值=%d / %d" % (len(set(lo16)), len(lo16)))
    # EV 相关候选（impl-10 §1.3）
    print("\n  EV 拨轮候选行（名字含 EV/EXP/WHEEL/DIAL，逐条列）:")
    for name, idv in rows:
        up = name.upper()
        if any(k in up for k in ("EV_COMP", "EXP_COMP", "WHEEL", "DIAL")):
            print("    %-44s 0x%08X" % (name, idv))


def main():
    print("#" * 78)
    print("# ev_event_recon.py — ⑩ EV 波轮事件流静态结构侦察（2.03 本地件）")
    print("#" * 78)
    d = open(DEFAULT_LIB, "rb").read()
    secs = sections(d)

    print("\n## 1. fb 线锚点 12B 签名复核（事件链三件套）")
    for name, va in [("Event::Event(ulong,uchar,uchar)", FB_EVENT_CTOR),
                     ("EventManager::push(Event*,bool)", FB_EVENT_PUSH),
                     ("Event::addParameter", FB_ADDPARAM),
                     ("MWF::ObjMsg::ObjMsg", FB_OBJMSG_CTOR)]:
        pat, n = sig12(d, secs, va)
        print("  %-36s VA 0x%08X  sig=%s  hits=%d"
              % (name, va, pat.hex() if pat else "-", n))
    # g_pEvtMgr 是数据符号，取 12B 数据指纹（非唯一性意义弱，仅指纹留档）
    fo = off_of(secs, FB_G_PEVTMGR)
    print("  %-36s VA 0x%08X  data12=%s (数据符号，指纹留档)"
          % ("g_pEvtMgr", FB_G_PEVTMGR, d[fo:fo + 12].hex() if fo is not None else "-"))

    rows = load_name_id_table(d, secs)
    if rows:
        id_space_analysis(rows)

    print("\n## 3. 输入通路锚点（impl-10 已勘 [F]，本脚本仅复核存在性）")
    for name, va in [("inner1", INNER1), ("setKeyInh", SETKEYINH),
                     ("setKeyInh内事件构造", EV_CTOR)]:
        fo = off_of(secs, va)
        print("  %-24s VA 0x%08X  prologue=%s" % (name, va, d[fo:fo + 8].hex() if fo is not None else "-"))
    print("  KEY_POS_MODE_DIAL=0x7026 禁滤红线 —— 白名单严禁收录")

    print("\n## 4. 结论文字段（供 doc-10 引用）")
    print("  - Event 构造 id 为首参 ulong（fb 表 #13）；push 进 g_pEvtMgr（fb 表 #11/#14）")
    print("  - 名字→id 表为静态注册面；运行时键码表由 0x120918 跨模块注入（impl-10 [F]）")
    print("  - EV 拨盘真实 id 离线不可定（运行时表）；候选集见分布节")
    return 0


if __name__ == "__main__":
    sys.exit(main())
