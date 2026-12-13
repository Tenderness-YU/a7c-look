#!/usr/bin/env bash
# 一键回滚到"已知可用"版本（21932 菜单 + sfx23 payload）
# 用法: bash build/rollback_good.sh   然后按提示重启相机
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
cp artifacts/known-good/MenuA7C2_sfx4_21932_good.mod artifacts/MenuA7C2_sfx4.mod
cp artifacts/known-good/sfx23_good.so payloads/sfx23.so
echo "已回滚产物："
ls -l artifacts/MenuA7C2_sfx4.mod payloads/sfx23.so
echo "下一步：断电重启 → 运行 tools/deploy_their_stack.py（mount/files/insmod/install）+ a7c_menu_deploy.py --so payloads/sfx23.so"
