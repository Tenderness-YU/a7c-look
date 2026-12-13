#!/usr/bin/env bash
# check_env.sh — 核对 WSL 侧 PIL 与 ARM 静态工具链
python3 -c 'import PIL; print("PIL ok", PIL.__version__)' || echo "PIL missing"
TC="$HOME/a7c-qemu/work/armv7-eabihf--glibc--stable-2020.08-1/bin/arm-linux-gcc"
ls "$HOME/a7c-qemu/work/armv7-eabihf--glibc--stable-2020.08-1/bin/" | head -12
printf '#include <stdio.h>\nint main(){printf("hi\\n");return 0;}\n' > /tmp/t.c
"$TC" -static -o /tmp/t /tmp/t.c && file /tmp/t && ls -la /tmp/t
