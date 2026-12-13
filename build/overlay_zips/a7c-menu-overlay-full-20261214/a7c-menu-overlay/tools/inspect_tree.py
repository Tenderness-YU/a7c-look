#!/usr/bin/env python3
"""Inspect a7c2 menu-tree.json structure (scratch helper)."""
import json, sys

path = sys.argv[1] if len(sys.argv) > 1 else r"C:\Users\周珏\Documents\kimi\workspace\a7c2-menu-reference\menu-tree.json"
d = json.load(open(path, encoding="utf-8"))
print(type(d).__name__)
if isinstance(d, dict):
    print("keys:", list(d.keys())[:20])
    for k, v in list(d.items())[:5]:
        print("==", k, type(v).__name__, (len(v) if hasattr(v, "__len__") else v))
        if isinstance(v, list) and v:
            print("   sample:", json.dumps(v[0], ensure_ascii=False)[:600])
        elif isinstance(v, dict):
            print("   subkeys:", list(v.keys())[:20])
elif isinstance(d, list):
    print("len:", len(d))
    print("sample:", json.dumps(d[0], ensure_ascii=False)[:800])
    print("sample:", json.dumps(d[1], ensure_ascii=False)[:800])
