#!/bin/sh
# build_menu_a7c2_sfx.sh —— 构建「插件页快门音面板」版 MenuA7C2.mod（FW 2.03）
#
# 历史（务必看，别再走回头路）：
#   2026-12-12 01:00 整段替换把 work/a7clut/.../menu_a7c2.c 尾部删掉；
#   复原出来的那份 draw 是「失败编辑」的半成品，实测在普通页就崩
#   （trace: TIN/GOT/DRAW mode=1 tab=2 pages=10 rows=5 之后没有 DEND）。
#   现在改用干净基线 vendor/menu_a7c2_zh.c（上游 v4.0 中文版，13824 B 已验证）
#   → 复制成 menu_a7c2_sfx.c 再加工。menu_a7c2.c 只作历史材料，不要再用它构建。
#
# 用法：
#   sh build/build_menu_a7c2_sfx.sh           # 正式版 → MenuA7C2_sfx4.mod
#   TRACE=1 sh build/build_menu_a7c2_sfx.sh   # 带埋点 → MenuA7C2_sfx4t.mod
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/.." && pwd)
# 默认用仓库内的源码（fw202_src/），保证 clone 后可直接构建；
# 若仓库内缺失则回退到外部工作树。
if [ -n "${A7CLUT:-}" ]; then S=$A7CLUT
elif [ -d "$ROOT/fw202_src/mods/menu_a7c2" ]; then S=$ROOT
else S=$ROOT/../work/a7clut; fi
BIN=${ARM_GCC_BIN:-$ROOT/../work/xpack/xpack-arm-none-eabi-gcc-15.2.1-1.1/bin}
REL_WB=${REL_WB:-build/menu_sfx}
if [ "${TRACE:-0}" = "1" ]; then
  REL_OUT=${REL_OUT:-artifacts/MenuA7C2_sfx4t.mod}
  EXTRA=-DA7C2_TRACE=1
else
  REL_OUT=${REL_OUT:-artifacts/MenuA7C2_sfx4.mod}
  EXTRA=
fi

CC="$BIN/arm-none-eabi-gcc.exe"
LD="$BIN/arm-none-eabi-ld.exe"
READELF="$BIN/arm-none-eabi-readelf.exe"
[ -x "$CC" ] || { echo "找不到 $CC" >&2; exit 1; }

cd "$S"
mkdir -p "$REL_WB" "$(dirname "$REL_OUT")"

# 注意：xpack 的 gcc 处理不了「中文绝对路径」，先 cd 到源码树、全程相对路径
FLAGS="-mthumb -mcpu=cortex-a5 -mfpu=vfpv3-d16 -mfloat-abi=softfp -Os -ffreestanding \
-fno-builtin -nostdlib -nostartfiles -fno-stack-protector -fomit-frame-pointer \
-Wno-unused-parameter -DA7C_FW_203=1 -DA7C2_PROBE=1 $EXTRA -fpie -fvisibility=hidden"

"$CC" $FLAGS -c fw202_src/mods/menu_a7c2/menu_a7c2_sfx.c -o "$REL_WB/a.o"
"$CC" $FLAGS -c fw202_src/mods/menu_a7c2/menu_a7c2_trampoline.S -o "$REL_WB/t.o"

# 红线：mod 里不能出现 .data.rel（指针数组 = 链接期绝对地址，不会被重定位 -> 必崩）
if "$READELF" -S "$REL_WB/a.o" | grep -q "data\.rel"; then
  echo "!! a.o 出现 .data.rel 段：源码里又有指针数组，先删掉再编" >&2
  exit 1
fi

"$LD" --build-id=none -T fw202_src/mlv2/mod_v2.ld "$REL_WB/a.o" "$REL_WB/t.o" -o "$REL_WB/a.elf"

python fw202_src/mlv2/pack_smod.py --elf "$REL_WB/a.elf" \
  --name "A7C II 菜单" --on a7c2_life --off a7c2_life --bss 81920 --auto-on \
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

python - "$REL_OUT" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
_, _, flags, _, code, _, bss, on, off, nh = struct.unpack_from("<III32s6I", d, 0)
assert flags & 0x8, "flags 少了 AUTO_ON(0x8)：核心不会调 a7c2_life"
print("flags=0x%x code=%d bss=%d on=0x%x hooks=%d  OK" % (flags, code, bss, on, nh))
PY

# 同步到部署目录（tools/deploy_their_stack.py 从这里取文件）
DEPLOY_PAY=${DEPLOY_PAY:-$ROOT/../work/a7c203_payload}
if [ -d "$DEPLOY_PAY" ]; then
  cp "$REL_OUT" "$DEPLOY_PAY/$(basename "$REL_OUT")" && echo "synced -> $DEPLOY_PAY/$(basename "$REL_OUT")"
fi
