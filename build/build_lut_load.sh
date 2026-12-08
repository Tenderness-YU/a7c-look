#!/bin/sh
# build_lut_load.sh - 编译 LUT 灌入器（独立静态 ELF，不加载进 im.elf）
#
# 产物：build/lut_load
# 用法（相机上）：./lut_load <bundle.bin> [起始槽] [灌完切到第几档]
#
# 为什么是独立 ELF：它只需要 write(2) 直接调内核模块的 FD 接口，
# 不需要 im.elf 的符号表，所以可以完全 freestanding、静态链接。
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/.." && pwd)
CC=${CC:-zig cc}
OUT="$ROOT/build"
mkdir -p "$OUT"

$CC -target arm-linux-gnueabihf -mcpu=cortex_a5-neon -mfpu=vfpv3-d16 \
    -mfloat-abi=hard -O2 -std=gnu99 \
    -ffreestanding -fno-builtin -fno-common -fno-stack-protector \
    -fno-unwind-tables -fno-asynchronous-unwind-tables \
    -Wall -Wextra -Wno-unused-parameter \
    -nostdlib -static -Wl,--gc-sections -Wl,--strip-all \
    -o "$OUT/lut_load" "$ROOT/src/lut_load.c"

ls -l "$OUT/lut_load"
cp "$OUT/lut_load" "$ROOT/payloads/lut_load"
python "$ROOT/tools/check_release.py"
