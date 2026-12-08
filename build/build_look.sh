#!/bin/sh
# build_look.sh - 编译 LOOK 滤镜浮层（hard-float，注入 im.elf 运行）
#
# 产物：build/look.so
# 依赖：zig（或任何能产 arm-linux-gnueabihf 的交叉编译器）
#   CC="/path/to/zig cc" sh build/build_look.sh
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/.." && pwd)
CC=${CC:-zig cc}
# 图层 ID 由 LOOK_BUILD_TAG 派生。**每次换库必须换 tag**：
# 同名 ID 的图层在旧实例还没退干净时会撞车，表现为「注入完就崩」。
# 不传就用当前时间，保证唯一。
TAG=${TAG:-$(date +%m%d%H%M%S)}
OUT="$ROOT/build"
mkdir -p "$OUT"

# Cortex-A5 / VFPv3-D16 / hard-float —— 与相机上的 im.elf 一致。
# -fno-builtin 防止编译器把字节循环变成对缺失 libc 的调用。
$CC -target arm-linux-gnueabihf -mcpu=cortex_a5-neon -mfpu=vfpv3-d16 \
    -mfloat-abi=hard -O2 -std=gnu99 \
    -ffreestanding -fno-builtin -fno-common -fno-stack-protector \
    -fno-unwind-tables -fno-asynchronous-unwind-tables \
    -fPIC -fvisibility=hidden -DLOOK_BUILD_TAG="\"$TAG\"" \
    -Wall -Wextra -Wno-unused-parameter -Wno-unused-function \
    -I"$ROOT/src" \
    -nostdlib -shared -Wl,--version-script="$ROOT/src/look.map" \
    -Wl,--gc-sections -Wl,--strip-all \
    -o "$OUT/look.so" "$ROOT/src/look203.c" "$ROOT/src/look_menu203.c"

ls -l "$OUT/look.so"
echo "LOOK_BUILD_TAG = $TAG"

# —— 编译即发布：同步到 payloads 并自检（防止「改了 build 忘了 payloads」）——
cp "$OUT/look.so" "$ROOT/payloads/look.so"
python "$ROOT/tools/check_release.py"
