#!/usr/bin/env bash
# boot_probe.sh — 同参数喂不同 initrd，10 秒截串口日志对比 unpack 行为
set -uo pipefail
ROOT="/mnt/c/Users/周珏/Documents/kimi/workspace/a7c-menu-overlay"
QEMU="$HOME/a7c-qemu/work/qemu-src/build-a7c/qemu-system-arm"
K="$HOME/a7c-qemu/work/kbuild-ui/arch/arm/boot/Image"
D=/tmp/ov-initrd-check
CMDLINE='console=ttyAM0,115200n8 cfg.uart=1 amba2.console=1 mem=1G@0 memrsv=0x1A5E000@0x02E68000 memrsv=512M@0x20000000:uc rdinit=/init loglevel=8'

probe() {
    local name="$1" initrd="$2"
    echo "===== probe: $name ====="
    timeout 12 "$QEMU" -M a7c -cpu cortex-a9 -smp 1 -m 1024 \
        -kernel "$K" -initrd "$initrd" -append "$CMDLINE" \
        -nodefaults -nic none -display none -serial stdio -monitor none -no-reboot \
        > "/tmp/probe-$name.log" 2>&1 || true
    grep -c 'Trying to unpack rootfs' "/tmp/probe-$name.log" | sed 's/^/unpack-line: /'
    grep -c 'A7C_OVERLAY_BOOT' "/tmp/probe-$name.log" | sed 's/^/overlay-boot: /'
    grep -c 'Kernel panic' "/tmp/probe-$name.log" | sed 's/^/panic: /'
    grep -m1 'Unable to handle\|Freeing initrd' "/tmp/probe-$name.log" || true
}

# A: gzip 小 initrd（与 drive_overlay 同法）
( cd "$D/initrd" && find . -print0 | cpio --null -o -H newc --quiet | gzip -n -1 > "$D/a.cpio.gz" )
probe A-gzip-small "$D/a.cpio.gz"

# B: 裸 cpio 小 initrd（不压缩）
( cd "$D/initrd" && find . -print0 | cpio --null -o -H newc --quiet > "$D/b.cpio" )
probe B-raw-small "$D/b.cpio"

# C: gzip 大 initrd（复用 a7c-qemu 既有 ui.cpio.gz，只读）
probe C-gzip-big "$HOME/a7c-qemu/work/ui.cpio.gz"
