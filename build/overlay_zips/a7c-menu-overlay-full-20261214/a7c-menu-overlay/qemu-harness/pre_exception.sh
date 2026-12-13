#!/usr/bin/env bash
# pre_exception.sh — 异常监视器之前的最后正常输出
D=/mnt/c/Users/周珏/Documents/kimi/workspace/a7c-menu-overlay/evidence/qemu-r1r2
for f in "$D"/serial-attempt1.log "$D"/serial-attempt2.log; do
    echo "=== $(basename "$f") pre-exception ==="
    grep -n 'Exception Syndrome\|Illeagle\|====' "$f" | head -3
    N=$(grep -n 'Illeagle' "$f" | head -1 | cut -d: -f1)
    if [ -n "$N" ]; then
        start=$((N-40))
        [ "$start" -lt 1 ] && start=1
        sed -n "${start},${N}p" "$f"
    fi
    echo
done
