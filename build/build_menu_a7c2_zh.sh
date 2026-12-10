#!/bin/sh
# build_menu_a7c2_zh.sh —— 重建中文版 MenuA7C2.mod（FW 2.03）
#
# 依赖：官方 arm-none-eabi-gcc 15.2.1（xpack），目录由 ARM_GCC_BIN 指定或默认 ../work/xpack/...
# 用法：
#   ARM_GCC_BIN=/path/to/bin sh build_menu_a7c2_zh.sh
#
# 产物：vendor/MenuA7C2_zh.mod
# 说明：
#   · 源 = vendor/menu_a7c2_zh.c（上游 tinthien7918 MIT 源码 + 中文串替换）
#   · 打包 = 上游 src/mlv2/pack_smod.py（已放开 .dynsym/.dynamic 跳过）
#   · 构建参数与上游 build_fw203.py 的 build_menu_a7c2() 完全一致
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
S=${SRC_DIR:-$HERE/../work/a7clut}          # 上游仓库（含 mlv2/ 与 trampoline）
WB=${WORK:-$HERE/build/menu_a7c2_zh}
BIN=${ARM_GCC_BIN:-$HERE/../work/xpack/xpack-arm-none-eabi-gcc-15.2.1-1.1/bin}

CC="$BIN/arm-none-eabi-gcc.exe"
LD="$BIN/arm-none-eabi-ld.exe"
[ -x "$CC" ] || { echo "找不到 $CC" >&2; exit 1; }

mkdir -p "$WB"
FLAGS="-mthumb -mcpu=cortex-a5 -mfpu=vfpv3-d16 -mfloat-abi=softfp -Os -ffreestanding \
-fno-builtin -nostdlib -nostartfiles -fno-stack-protector -fomit-frame-pointer \
-Wno-unused-parameter -DA7C_FW_203=1 -fpie -fvisibility=hidden"

"$CC" $FLAGS -c "$HERE/vendor/menu_a7c2_zh.c" -o "$WB/a.o"
"$CC" $FLAGS -c "$S/fw202_src/mods/menu_a7c2/menu_a7c2_trampoline.S" -o "$WB/t.o"
"$LD" --build-id=none -T "$S/fw202_src/mlv2/mod_v2.ld" "$WB/a.o" "$WB/t.o" -o "$WB/a.elf"

python "$S/fw202_src/mlv2/pack_smod.py" --elf "$WB/a.elf" \
  --name "A7C II Menu" --on a7c2_life --off a7c2_life --bss 81920 \
  --hook "0x0659ffd6:90b583b000af04467960:a7c2_evq_push_trampoline" \
  --reloc-layout "$S/fw202_src/mods/menu_touch_full/reference_layout_ilce7c.txt" \
  --data-symbol RAIL_TO_TAB \
  --no-reloc 0x15010042 --no-reloc 0x15010052 --no-reloc 0x15010062 \
  --no-reloc 0x15010072 --no-reloc 0x15010082 --no-reloc 0x15010092 \
  --no-reloc 0x150100a2 --no-reloc 0x150100f2 \
  --out "$HERE/vendor/MenuA7C2_zh.mod"

ls -l "$HERE/vendor/MenuA7C2_zh.mod"
