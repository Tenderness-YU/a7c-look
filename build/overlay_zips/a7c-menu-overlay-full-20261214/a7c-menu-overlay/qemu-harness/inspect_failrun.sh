#!/usr/bin/env bash
# inspect_failrun.sh — 检查失败冒烟轮次的日志与基线差异
R=/root/a7c-qemu/devloop/runs/20261213-184038-a7c-menu-overlay-r1r2-smoke1
ls "$R"
OUT=$(cat "$R/output-dir.txt" 2>/dev/null || true)
echo "OUT=$OUT"
if [ -n "$OUT" ] && [ -f "$OUT/serial.log" ]; then
    echo "=== fail run boot milestones ==="
    grep -n 'kernel_init\|do_basic_setup\|unpack\|devtmpfs\|init_irq\|Brought up\|panic\|Unable' "$OUT/serial.log" | head -25
    echo "=== compare: baseline milestones ==="
    grep -n 'kernel_init\|do_basic_setup\|unpack\|devtmpfs\|init_irq\|Brought up' \
        "/mnt/c/Users/周珏/Documents/kimi/workspace/a7c-qemu-evidence/20261213-104955/serial.log" | head -25
fi
