#!/usr/bin/env bash
# build.sh — a7c-menu-overlay 一键构建
#   host  预览器（x86，几何迭代用）
#   agent QEMU guest 叠层 agent（ARM 静态，兼 init）
#   mod   mlv2 SMOD v2 .mod（2.03 目标；需 pack_smod.py + ARM 工具链）
# 用法: bash build.sh [host|agent|mod|all]
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"

TC="$HOME/a7c-qemu/work/armv7-eabihf--glibc--stable-2020.08-1/bin/arm-linux-gcc"
TCLD="$HOME/a7c-qemu/work/armv7-eabihf--glibc--stable-2020.08-1/bin/arm-linux-ld"
# agent 用 musl 静态（glibc ≥3.2 内核门槛会令 init 在 Sony 3.0.27 内核上
# FATAL: kernel too old 崩溃；musl 无此门槛）。mod 构建仍用上面 glibc 工具链。
MUSL_GCC="${MUSL_GCC:-$HOME/a7c-qemu/work/agent-A-musl/inst/bin/musl-gcc}"
PACK="$ROOT/work/sony-a7c-lut-and-menu/fw202_src/mlv2/pack_smod.py"
MODLD="$ROOT/work/sony-a7c-lut-and-menu/fw202_src/mlv2/mod_v2.ld"

TARGET="${1:-all}"

build_host() {
    echo "== build host preview =="
    mkdir -p build/host
    # 批2 集成：fn_grid(R3)/my_menu(R4) 三线共用（host 线不受 OV_MOD_BUILD 约束）
    gcc -O2 -Wall -Wextra -std=c99 -o build/host/host_preview \
        src/host_preview.c src/menu_model.c src/menu_data.c src/overlay_render.c \
        src/fn_grid.c src/my_menu.c src/confirm_touch.c src/look_entry.c src/interval_shot.c -lm
    echo "ok: build/host/host_preview"
}

build_agent() {
    echo "== build QEMU overlay agent (ARM static) =="
    [ -x "$TC" ] || { echo "missing toolchain: $TC"; exit 1; }
    mkdir -p build/agent
    # -Wl,--wrap=__uname：glibc 2.31 静态 crt1 的内核版本门禁要求 ≥4.9.0（buildroot
    # 工具链配置），Sony 内核 3.0.27 会 __libc_fatal("FATAL: kernel too old")。
    # wrap 后由 overlay_agent.c 的 __wrap___uname 向 glibc 报 4.9.1，真实 uname 不受影响。
    # （备选 musl/uclibc 工具链不存在于 ~/a7c-qemu/work；freestanding 方案工作量大，
    #  本方案已验证可行。-lm 无 soft-float 污染：工具链为 armv7-eabihf 硬浮点，
    #  且 src 渲染实际不引用 libm 符号，保留仅为 host 构建口径一致。）
    "$TC" -static -O2 -Wall -Wextra -std=gnu99 -I"$ROOT/src" \
        -Wl,--wrap=__uname \
        -o build/agent/overlay_agent \
        qemu-harness/overlay_agent.c src/menu_model.c src/menu_data.c src/overlay_render.c \
        src/fn_grid.c src/my_menu.c src/confirm_touch.c src/look_entry.c src/interval_shot.c -lm
    file build/agent/overlay_agent
    echo "ok: build/agent/overlay_agent"
}

build_mod() {
    echo "== build mlv2 SMOD v2 .mod =="
    [ -x "$TC" ] || { echo "missing toolchain: $TC"; exit 1; }
    [ -f "$PACK" ] || { echo "missing pack_smod.py（先执行 work/collect_refs.sh 收集底座）"; exit 1; }
    mkdir -p build/mod
    local CFLAGS="-mthumb -mcpu=cortex-a5 -mfpu=vfpv3-d16 -mfloat-abi=softfp -Os"
    CFLAGS="$CFLAGS -ffreestanding -fno-builtin -nostdlib -nostartfiles"
    CFLAGS="$CFLAGS -fno-stack-protector -fomit-frame-pointer -fpie -fvisibility=hidden"
    CFLAGS="$CFLAGS -DOV_MOD_BUILD -I$ROOT/src -I$ROOT/build/include"
    $TC $CFLAGS -c src/menu_overlay_mod.c -o build/mod/menu_overlay_mod.o
    $TC $CFLAGS -c src/menu_model.c -o build/mod/menu_model.o
    $TC $CFLAGS -c src/menu_data.c -o build/mod/menu_data.o
    $TC $CFLAGS -c src/menu_overlay_mod_render.c -o build/mod/menu_overlay_mod_render.o
    $TC $CFLAGS -c src/overlay_render.c -o build/mod/overlay_render.o
    $TC $CFLAGS -c src/mod_support.c -o build/mod/mod_support.o
    # 批2 集成：R3 fn_grid / R4 my_menu（freestanding 口径 -DOV_MOD_BUILD，
    # 静态数据经 .text.ovdata 宏进可写段；无 libc 依赖，mod_support 覆盖 memcpy 级符号）
    $TC $CFLAGS -c src/fn_grid.c -o build/mod/fn_grid.o
    $TC $CFLAGS -c src/my_menu.c -o build/mod/my_menu.o
    # 批3 集成：R6 confirm_touch / R5 look_entry / R7 interval_shot（freestanding 口径同上）
    $TC $CFLAGS -c src/confirm_touch.c -o build/mod/confirm_touch.o
    $TC $CFLAGS -c src/look_entry.c -o build/mod/look_entry.o
    $TC $CFLAGS -c src/interval_shot.c -o build/mod/interval_shot.o
    $TCLD --build-id=none -T "$MODLD" \
        build/mod/menu_overlay_mod.o build/mod/menu_model.o build/mod/menu_data.o \
        build/mod/menu_overlay_mod_render.o build/mod/overlay_render.o build/mod/mod_support.o \
        build/mod/fn_grid.o build/mod/my_menu.o build/mod/confirm_touch.o \
        build/mod/look_entry.o build/mod/interval_shot.o \
        -o build/mod/menu_overlay.elf
    python3 "$PACK" --elf build/mod/menu_overlay.elf --name "A7CII Menu Overlay" \
        --on ov_mod_life --off ov_mod_life --bss 256 \
        --out build/mod/MenuOverlay.mod
    ls -la build/mod/MenuOverlay.mod
    echo "ok: build/mod/MenuOverlay.mod"
}

case "$TARGET" in
    host) build_host ;;
    agent) build_agent ;;
    mod) build_mod ;;
    all) build_host; build_agent; build_mod ;;
    *) echo "usage: bash build.sh [host|agent|mod|all]"; exit 2 ;;
esac
