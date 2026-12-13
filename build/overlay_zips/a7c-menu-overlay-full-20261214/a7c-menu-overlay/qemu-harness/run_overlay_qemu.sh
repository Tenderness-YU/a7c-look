#!/usr/bin/env bash
# run_overlay_qemu.sh — 构建 agent 并跑一轮 QEMU 叠层脚本
# 用法: bash run_overlay_qemu.sh <输出目录> <命令脚本> [burners]
#
# burners：QEMU 启动竞态限速（a7c-qemu 内核 3.0.27-rt106 proc 初始化竞态与 guest
# 速度相关，实测 BogoMIPS ≳1550 高概率翻车）——用占核负载把 TCG 压回 ~1200-1400 区间。
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${1:?用法: run_overlay_qemu.sh <输出目录> <命令脚本> [burners]}"
SCRIPT="${2:?用法: run_overlay_qemu.sh <输出目录> <命令脚本> [burners]}"
N="${3:-4}"

bash "$ROOT/build.sh" agent
mkdir -p "$OUT"

PIDS=""
for i in $(seq 1 "$N"); do
    ( while :; do :; done ) &
    PIDS="$PIDS $!"
done
trap 'kill $PIDS 2>/dev/null || true' EXIT
sleep 1

python3 "$ROOT/qemu-harness/drive_overlay.py" --out "$OUT" --script "$SCRIPT" \
    --agent "$ROOT/build/agent/overlay_agent" 2>&1 | tee "$OUT/driver.log"
