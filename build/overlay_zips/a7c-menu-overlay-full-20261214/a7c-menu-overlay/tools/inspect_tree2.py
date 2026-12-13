#!/usr/bin/env python3
"""Deeper inspection: tab/entry distribution in menu-tree.json."""
import json, sys, collections

path = sys.argv[1]
d = json.load(open(path, encoding="utf-8"))
pages = d["pages"]
tabs = collections.Counter(p.get("tab") for p in pages)
print("tabs:", tabs.most_common())
print("kinds:", collections.Counter(p.get("kind") for p in pages).most_common())
print("popup_types:", collections.Counter(p.get("popup_type") for p in pages).most_common())
# entries under a few tabs
for tab in ["对焦", "拍摄", "主"]:
    ents = [p.get("entry") for p in pages if p.get("tab") == tab][:30]
    print(f"== {tab} ({len([p for p in pages if p.get('tab')==tab])}):", ents)
# what other keys exist
keys = collections.Counter()
for p in pages:
    keys.update(p.keys())
print("page fields:", keys.most_common())
# sample a 对焦 page fully
for p in pages:
    if p.get("tab") == "对焦":
        print("full sample:", json.dumps(p, ensure_ascii=False)[:1200])
        break
