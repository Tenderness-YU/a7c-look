#!/usr/bin/env bash
# diag_got.sh — 查 overlay_render.o 的 GOT 相关重定位
TC="$HOME/a7c-qemu/work/armv7-eabihf--glibc--stable-2020.08-1/bin/arm-linux-objdump"
$TC -r /mnt/c/Users/周珏/Documents/kimi/workspace/a7c-menu-overlay/build/mod/overlay_render.o | grep -i 'got\|global' | head
echo ---
$TC -r /mnt/c/Users/周珏/Documents/kimi/workspace/a7c-menu-overlay/build/mod/overlay_render.o | head -25
