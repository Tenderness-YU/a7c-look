#!/usr/bin/env bash
# inspect_failrun2.sh — 找最新 output 轮次的 serial.log 对比基线
ls -t /root/a7c-qemu/output | head -5
D=$(ls -t /root/a7c-qemu/output | head -1)
echo "latest=$D"
if [ -f "/root/a7c-qemu/output/$D/serial.log" ]; then
    echo "=== fail run boot milestones ==="
    grep -n 'kernel_init\|do_basic_setup\|unpack\|devtmpfs\|init_irq\|Brought up\|panic\|Unable' "/root/a7c-qemu/output/$D/serial.log" | head -25
fi
echo "=== baseline milestones ==="
grep -n 'kernel_init\|do_basic_setup\|unpack\|devtmpfs\|init_irq\|Brought up' \
    "/mnt/c/Users/周珏/Documents/kimi/workspace/a7c-qemu-evidence/20261213-104955/serial.log" | head -25
