#!/bin/sh
# build_menu_a7c2_sfx.sh —— 重建带「Mods 页快门音面板」的 MenuA7C2.mod（FW 2.03）
#
# 为什么有这个脚本：
#   2026-12-12 01:00 整段替换把 menu_a7c2.c 尾部约 630 行删掉了，
#   而源码当时还没入库 → 只能靠 docs/recover 的残留 + 上游实现重建。
#   以后一律用本脚本构建，产物固定落在 work/a7c203_payload/。
#
# 用法：
#   sh build/build_menu_a7c2_sfx.sh
#   ARM_GCC_BIN=/path/to/bin sh build/build_menu_a7c2_sfx.sh
#
# 源：work/a7clut/fw202_src/mods/menu_a7c2/menu_a7c2.c
# 产物：work/a7c203_payload/MenuA7C2_sfx3.mod
#
# 注意：xpack 的 gcc 处理不了「中文绝对路径」，所以这里先 cd 到源码树，
#       全程用相对路径（相对路径里不含中文）。
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/.." && pwd)
S=${A7CLUT:-$ROOT/../work/a7clut}
BIN=${ARM_GCC_BIN:-$ROOT/../work/xpack/xpack-arm-none-eabi-gcc-15.2.1-1.1/bin}
REL_WB=${REL_WB:-../a7c-look/build/menu_a7c2_sfx}
REL_OUT=${REL_OUT:-../a7c203_payload/MenuA7C2_sfx3.mod}

CC="$BIN/arm-none-eabi-gcc.exe"
LD="$BIN/arm-none-eabi-ld.exe"
[ -x "$CC" ] || { echo "找不到 $CC" >&2; exit 1; }

cd "$S"
mkdir -p "$REL_WB" "$(dirname "$REL_OUT")"

FLAGS="-mthumb -mcpu=cortex-a5 -mfpu=vfpv3-d16 -mfloat-abi=softfp -Os -ffreestanding \
-fno-builtin -nostdlib -nostartfiles -fno-stack-protector -fomit-frame-pointer \
-Wall -Wextra -Werror -Wno-unused-parameter -DA7C_FW_203=1 -fpie -fvisibility=hidden"

"$CC" $FLAGS -c fw202_src/mods/menu_a7c2/menu_a7c2.c -o "$REL_WB/a.o"
"$CC" $FLAGS -c fw202_src/mods/menu_a7c2/menu_a7c2_trampoline.S -o "$REL_WB/t.o"
"$LD" --build-id=none -T fw202_src/mlv2/mod_v2.ld "$REL_WB/a.o" "$REL_WB/t.o" -o "$REL_WB/a.elf"

python fw202_src/mlv2/pack_smod.py --elf "$REL_WB/a.elf" \
  --name "A7C II Menu" --on a7c2_life --off a7c2_life --bss 81920 --auto-on \
  --hook "0x0659ffd6:90b583b000af04467960:a7c2_evq_push_trampoline" \
  --reloc-layout fw202_src/mods/menu_touch_full/reference_layout_ilce7c.txt \
  --data-symbol RAIL_TO_TAB \
  --no-reloc 0x15010041 --no-reloc 0x15010042 \
  --no-reloc 0x15010051 --no-reloc 0x15010052 \
  --no-reloc 0x15010061 --no-reloc 0x15010062 \
  --no-reloc 0x15010071 --no-reloc 0x15010072 \
  --no-reloc 0x15010081 --no-reloc 0x15010082 \
  --no-reloc 0x15010092 --no-reloc 0x150100a2 \
  --no-reloc 0x150100f1 --no-reloc 0x150100f2 \
  --out "$REL_OUT"

ls -l "$REL_OUT"
