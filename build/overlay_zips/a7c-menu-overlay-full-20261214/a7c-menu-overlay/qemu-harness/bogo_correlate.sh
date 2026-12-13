#!/usr/bin/env bash
# bogo_correlate.sh — 今天所有 QEMU 轮次的 BogoMIPS vs 成败相关性
for D in $(ls -t /root/a7c-qemu/output | head -30); do
    LOG="/root/a7c-qemu/output/$D/serial.log"
    [ -f "$LOG" ] || continue
    bogo=$(grep -m1 'Calibrating' "$LOG" | grep -o '[0-9.]\+ BogoMIPS')
    ui=$(grep -c 'A7C_UI_BOOT' "$LOG")
    pan=$(grep -c 'Kernel panic' "$LOG")
    echo "$D bogo=$bogo ui_boot=$ui panic=$pan"
done
