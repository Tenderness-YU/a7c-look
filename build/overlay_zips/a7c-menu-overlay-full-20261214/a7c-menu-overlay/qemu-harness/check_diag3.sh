#!/usr/bin/env bash
# check_diag3.sh — 检查 qemu-r1r2 分轮日志的启动结局
D=/mnt/c/Users/周珏/Documents/kimi/workspace/a7c-menu-overlay/evidence/qemu-r1r2
for f in "$D"/serial-attempt*.log; do
    [ -f "$f" ] || continue
    bogo=$(grep -m1 'Calibrating' "$f" | grep -o '[0-9.]\+ BogoMIPS')
    ov=$(grep -c 'A7C_OVERLAY_BOOT' "$f")
    cap=$(grep -c 'UI_CAPTURE_READY' "$f")
    pan=$(grep -c 'Attempted to kill init' "$f")
    echo "$(basename "$f") bogo=$bogo overlay_boot=$ov ready=$cap panic=$pan"
done
