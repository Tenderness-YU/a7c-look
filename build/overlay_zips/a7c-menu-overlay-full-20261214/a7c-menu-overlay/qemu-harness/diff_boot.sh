#!/usr/bin/env bash
# diff_boot.sh — 对比基线与失败轮的启动段落差异
BASE="/mnt/c/Users/周珏/Documents/kimi/workspace/a7c-qemu-evidence/20261213-104955/serial.log"
D=$(ls -t ~/a7c-qemu/output | head -1)
FAIL="/root/a7c-qemu/output/$D/serial.log"
mkdir -p /mnt/c/Users/周珏/Documents/kimi/workspace/a7c-menu-overlay/evidence/diag
grep -v '^$' "$BASE" | head -110 > /tmp/base-head.txt
grep -v '^$' "$FAIL" | head -110 > /tmp/fail-head.txt
diff /tmp/base-head.txt /tmp/fail-head.txt | head -60
echo "=== BogoMIPS ==="
grep -m1 'Calibrating' "$BASE"; grep -m1 'Calibrating' "$FAIL"
echo "=== TSC ==="
grep -m1 'Synthetic TSC' "$BASE"; grep -m1 'Synthetic TSC' "$FAIL"
