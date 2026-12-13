#!/usr/bin/env bash
# throttle_probe.sh — 验证「降低 QEMU 有效速度 → 内核启动竞态不再翻车」假说
set -uo pipefail
QEMU="$HOME/a7c-qemu/work/qemu-src/build-a7c/qemu-system-arm"
K="$HOME/a7c-qemu/work/kbuild-ui/arch/arm/boot/Image"
CMDLINE='console=ttyAM0,115200n8 cfg.uart=1 amba2.console=1 mem=1G@0 memrsv=0x1A5E000@0x02E68000 memrsv=512M@0x20000000:uc rdinit=/init loglevel=8'

burn() { # 占核负载，压制 QEMU 有效速度
    local n="$1"
    for i in $(seq 1 "$n"); do
        ( while :; do :; done ) &
        echo $! >> /tmp/burners.pid
    done
}

run_probe() {
    local tag="$1" n="$2"
    : > /tmp/burners.pid
    burn "$n"
    sleep 1
    timeout 40 "$QEMU" -M a7c -cpu cortex-a9 -smp 1 -m 1024 \
        -kernel "$K" -initrd "$HOME/a7c-qemu/work/ui.cpio.gz" -append "$CMDLINE" \
        -nodefaults -nic none -display none -serial stdio -monitor none -no-reboot \
        > "/tmp/th-$tag.log" 2>&1 || true
    kill $(cat /tmp/burners.pid) 2>/dev/null
    wait 2>/dev/null
    echo "$tag burners=$n: bogo=$(grep -m1 'Calibrating' /tmp/th-$tag.log | grep -o '[0-9.]* BogoMIPS') ui_boot=$(grep -c A7C_UI_BOOT /tmp/th-$tag.log) panic=$(grep -c 'Kernel panic' /tmp/th-$tag.log)"
}

run_probe t0 0
run_probe t2 2
run_probe t4 4
run_probe t6 6
run_probe t8 8
