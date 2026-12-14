#!/usr/bin/env bash
# 回退 SD-Boot 固化安装（恢复原厂自启状态）
#   用法: bash build/rollback_sdboot.sh
# 效果: 清空 /etc/ld.so.preload（先留 .bak），移除 /setting/a7c_boot 的 6 件
#       SD 卡上的 a7c_boot/ mods/ 不受影响（需要时手动删或建 A7C_OFF）
set -eu
cd "$(dirname "$0")/.."
python - <<'PY'
import sys; sys.path.insert(0,'deps'); sys.path.insert(0,'tools')
import a7c_compat
cam=a7c_compat.install(verbose=False)
def q(c,t=40):
    rc,o=cam.sh(c, timeout=t); return (o or '').strip()
print('1) 备份 preload -> /tmp/jiritsu/ld.so.preload.bak')
print('   ', q('cp /etc/ld.so.preload /tmp/jiritsu/ld.so.preload.bak 2>/dev/null; echo done'))
print('2) 清空 preload（保留空文件，最保守）')
print('   ', q(': > /etc/ld.so.preload; echo done'))
print('3) 移除引导六件（先备份目录）')
print('   ', q('cp -r /setting/a7c_boot /tmp/jiritsu/a7c_boot.bak 2>/dev/null; rm -rf /setting/a7c_boot; echo done'))
print('4) 复核')
print('   preload:', q('cat /etc/ld.so.preload 2>&1') or '(空)')
print('   bootdir:', q('ls /setting/a7c_boot 2>&1'))
PY
echo "已回退。请断电重启（取电池 30 秒）恢复纯原厂启动。"
