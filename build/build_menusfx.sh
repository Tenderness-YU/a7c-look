#!/bin/sh
# build_menusfx.sh - 编译音效菜单（快门声 + LOOK 入口）
#
# 产物：build/menusfx.so
#
# 注意浮点 ABI：这个模块是 **soft-float**（ELF flags 0x5000200），
# 和浮层的 hard-float（0x5000400）不同。两者是独立的 .so，各自加载，
# 但编译参数不能混用 —— 混了会得到 ABI 不匹配的产物，加载即崩。
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/.." && pwd)
CC=${CC:-zig cc}
OUT="$ROOT/build"
mkdir -p "$OUT"

$CC -target arm-linux-gnueabi -mcpu=cortex_a5 -mfloat-abi=soft -Os -std=gnu99 -ffunction-sections -fdata-sections \
    -ffreestanding -fno-builtin -fno-common -fno-stack-protector \
    -fno-unwind-tables -fno-asynchronous-unwind-tables \
    -fPIC -fvisibility=hidden \
    -Wall -Wextra -Wno-unused-parameter \
    -I"$ROOT/src" \
    -nostdlib -shared -Wl,-soname,menusfx.so \
    -Wl,--gc-sections -Wl,--strip-all -o "$OUT/menusfx.so" "$ROOT/src/menusfx.c"

ls -l "$OUT/menusfx.so"

# —— 编译即发布：同步到 payloads 并自检（防止「改了 build 忘了 payloads」）——
cp "$OUT/menusfx.so" "$ROOT/payloads/menusfx.so"
python "$ROOT/tools/check_release.py"
