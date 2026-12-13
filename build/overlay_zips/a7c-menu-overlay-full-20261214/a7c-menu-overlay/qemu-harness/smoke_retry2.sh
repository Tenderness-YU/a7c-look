#!/usr/bin/env bash
# smoke_retry2.sh — 再统计 devloop 冒烟通过率（3 轮）
for i in 3 4 5; do
    echo "===== smoke attempt $i ====="
    out=$(bash /root/a7c-qemu/devloop/run_via_hub.sh "r1r2-retry$i" 2>/dev/null)
    rc=$?
    last=$(printf '%s\n' "$out" | tail -n 1)
    echo "rc=$rc"
    echo "$last" | head -c 400
    echo
    sleep 3
done
