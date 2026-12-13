#!/usr/bin/env bash
# check_artifacts.sh — 核对 a7c-qemu 关键工件时间戳与大小
ls -la ~/a7c-qemu/work/kbuild-ui/arch/arm/boot/Image \
       ~/a7c-qemu/work/qemu-src/build-a7c/qemu-system-arm \
       ~/a7c-qemu/work/ui.cpio.gz \
       ~/a7c-qemu/work/initramfs-ui/usr/lib/libuiobserve.so 2>&1
echo "--- newest files under work/ (top 15) ---"
find ~/a7c-qemu/work -maxdepth 2 -newermt "2026-12-13 12:50" -type f 2>/dev/null | head -15
echo "--- newest output dirs ---"
ls -t ~/a7c-qemu/output | head -3
echo "--- latest fail crash region (serial.log 110..150) ---"
D=$(ls -t ~/a7c-qemu/output | head -1)
sed -n '110,150p' "/root/a7c-qemu/output/$D/serial.log" | grep -v '^$' | head -30
