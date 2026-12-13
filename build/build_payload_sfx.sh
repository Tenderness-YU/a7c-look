#!/usr/bin/env bash
# 构建 payload（注入 im.elf 的 .so）
#   用法: bash build/build_payload_sfx.sh [名字]      默认 sfx23
# 输出: payloads/<名字>.so
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

NAME=${1:-sfx23}
OUT="payloads/${NAME}.so"

command -v zig >/dev/null 2>&1 || { echo "需要 zig（本机 0.15.x 验证过）" >&2; exit 1; }

zig cc -target arm-linux-gnueabi -mcpu=cortex_a5 -mfloat-abi=soft \
  -Os -std=gnu99 -ffunction-sections -fdata-sections -ffreestanding \
  -fno-builtin -fno-common -fno-stack-protector \
  -fno-unwind-tables -fno-asynchronous-unwind-tables \
  -fPIC -fvisibility=hidden -Wall -Wextra -Wno-unused-parameter -Isrc \
  -nostdlib -shared -Wl,-soname,"${NAME}.so" -Wl,--gc-sections -Wl,--strip-all \
  -o "$OUT" src/sfx_only.c

ls -l "$OUT"
echo "sha256: $(sha256sum "$OUT" | cut -d' ' -f1)"
