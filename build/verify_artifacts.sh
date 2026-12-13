#!/usr/bin/env bash
# 一键校验：仓库源码能否逐字节重建出已发布的产物
#   菜单: fw202_src/mods/menu_a7c2/menu_a7c2_sfx.c  -> artifacts/MenuA7C2_sfx4.mod
#   payload: src/sfx_only.c                        -> payloads/sfx24.so
# 说明: 相机上实际部署的是 payloads/sfx23.so（对焦包围禁用版），
#       其源码状态为 sfx_only.c + BKT_DISABLED（见 docs 说明），当前源码对应 sfx24。
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

md5() { python -c "import hashlib,sys;print(hashlib.md5(open(sys.argv[1],'rb').read()).hexdigest())" "$1"; }

echo "== 菜单 =="
before=$(md5 artifacts/MenuA7C2_sfx4.mod)
bash build/build_menu_a7c2_sfx.sh >/dev/null 2>&1
after=$(md5 artifacts/MenuA7C2_sfx4.mod)
[ "$before" = "$after" ] && echo "  OK  $after（源码可重现）" || { echo "  FAIL 重建=$after 已发布=$before"; exit 1; }

echo "== payload =="
before_p=$(md5 payloads/sfx24.so)
bash build/build_payload_sfx.sh sfx24 >/dev/null 2>&1
after_p=$(md5 payloads/sfx24.so)
[ "$before_p" = "$after_p" ] && echo "  OK  $after_p（源码可重现）" || { echo "  FAIL 重建=$after_p 已发布=$before_p"; exit 1; }

echo "== 哈希清单 =="
cat artifacts/SHA256SUMS_MOD.txt 2>/dev/null | sed 's/^/  /'
