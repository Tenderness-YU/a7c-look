#!/usr/bin/env bash
# probe_cwd.sh — 验证 cwd 是否影响启动
set -uo pipefail
QEMU="$HOME/a7c-qemu/work/qemu-src/build-a7c/qemu-system-arm"
K="$HOME/a7c-qemu/work/kbuild-ui/arch/arm/boot/Image"
CMDLINE='console=ttyAM0,115200n8 cfg.uart=1 amba2.console=1 mem=1G@0 memrsv=0x1A5E000@0x02E68000 memrsv=512M@0x20000000:uc rdinit=/init loglevel=8'
run() {
    local tag="$1" dir="$2"
    ( cd "$dir" && timeout 25 "$QEMU" -M a7c -cpu cortex-a9 -smp 1 -m 1024 \
        -kernel "$K" -initrd "$HOME/a7c-qemu/work/ui.cpio.gz" -append "$CMDLINE" \
        -nodefaults -nic none -display none -serial stdio -monitor none -no-reboot \
        > "/tmp/pc-$tag.log" 2>&1 ) || true
    echo "$tag: unpack=$(grep -c 'Trying to unpack' /tmp/pc-$tag.log) ui_boot=$(grep -c A7C_UI_BOOT /tmp/pc-$tag.log) panic=$(grep -c 'Kernel panic' /tmp/pc-$tag.log)"
}
run cwd-home "$HOME"
run cwd-a7c "$HOME/a7c-qemu"
run cwd-tmp /tmp
