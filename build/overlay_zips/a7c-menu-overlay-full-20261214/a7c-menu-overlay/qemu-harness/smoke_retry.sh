#!/usr/bin/env bash
# smoke_retry.sh — 连跑 devloop 冒烟 2 轮，统计通过率（观察 TCG 时序竞态偶发性）
for i in 1 2; do
    echo "===== smoke attempt $i ====="
    out=$(bash /root/a7c-qemu/devloop/run_via_hub.sh "r1r2-retry$i" 2>/dev/null)
    rc=$?
    last=$(printf '%s\n' "$out" | tail -n 1)
    echo "rc=$rc json=$last"
    sleep 5
done
