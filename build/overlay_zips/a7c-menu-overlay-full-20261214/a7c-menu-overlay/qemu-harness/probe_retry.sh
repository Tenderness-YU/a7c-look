#!/usr/bin/env bash
# probe_retry.sh — 同参数重复启动基线 initrd，统计成功/失败
set -uo pipefail
QEMU="$HOME/a7c-qemu/work/qemu-src/build-a7c/qemu-system-arm"
K="$HOME/a7c-qemu/work/kbuild-ui/arch/arm/boot/Image"
CMDLINE='console=ttyAM0,115200n8 cfg.uart=1 amba2.console=1 mem=1G@0 memrsv=0x1A5E000@0x02E68000 memrsv=512M@0x20000000:uc rdinit=/init loglevel=8'
for i in 1 2 3; do
    timeout 25 "$QEMU" -M a7c -cpu cortex-a9 -smp 1 -m 1024 \
        -kernel "$K" -initrd "$HOME/a7c-qemu/work/ui.cpio.gz" -append "$CMDLINE" \
        -nodefaults -nic none -display none -serial stdio -monitor none -no-reboot \
        > "/tmp/retry-$i.log" 2>&1 || true
    u=$(grep -c 'Trying to unpack rootfs' "/tmp/retry-$i.log")
    b=$(grep -c 'A7C_UI_BOOT' "/tmp/retry-$i.log")
    p=$(grep -c 'Kernel panic' "/tmp/retry-$i.log")
    echo "run$i: unpack=$u ui_boot=$b panic=$p"
done
