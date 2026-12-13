#!/usr/bin/env bash
# check_initrd.sh — 手工复现 initrd 打包并核验内容
set -euo pipefail
ROOT="/mnt/c/Users/周珏/Documents/kimi/workspace/a7c-menu-overlay"
D=/tmp/ov-initrd-check
rm -rf "$D"; mkdir -p "$D/initrd"
cp "$ROOT/build/agent/overlay_agent" "$D/initrd/init"
chmod 755 "$D/initrd/init"
( cd "$D/initrd" && find . -print0 | cpio --null -o -H newc --quiet | gzip -n -1 > "$D/init.cpio.gz" )
ls -la "$D/init.cpio.gz"
echo "--- gzip test ---"
gzip -t "$D/init.cpio.gz" && echo "gzip ok"
echo "--- listing ---"
gzip -dc "$D/init.cpio.gz" | cpio -t
echo "--- sizes ---"
wc -c "$D/initrd/init"
