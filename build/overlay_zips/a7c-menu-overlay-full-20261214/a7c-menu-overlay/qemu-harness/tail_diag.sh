#!/usr/bin/env bash
# tail_diag.sh — 看 attempt 日志尾部卡点
D=/mnt/c/Users/周珏/Documents/kimi/workspace/a7c-menu-overlay/evidence/qemu-r1r2
for f in "$D"/serial-attempt1.log "$D"/serial-attempt2.log; do
    echo "=== $(basename "$f") tail ==="
    tail -12 "$f"
    echo
done
