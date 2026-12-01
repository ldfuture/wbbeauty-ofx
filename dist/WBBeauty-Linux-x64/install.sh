#!/usr/bin/env bash
# WB Beauty —— DaVinci Resolve OFX 插件安装脚本 (Linux x86-64)
set -e

DIR="$(cd "$(dirname "$0")" && pwd)"
echo "== WB Beauty 安装 =="

# 优先用户级目录（无需 root），其次系统级
CANDIDATES=(
  "$HOME/.local/share/DaVinciResolve/Plugins/OFX"
  "/opt/resolve/plugins/OFX"
)
TARGET=""
for c in "${CANDIDATES[@]}"; do
  if [ -d "$(dirname "$c")" ]; then
    TARGET="$c"
    break
  fi
done
if [ -z "$TARGET" ]; then
  TARGET="$HOME/.local/share/DaVinciResolve/Plugins/OFX"
  mkdir -p "$TARGET"
fi

PLUGIN_DIR="$TARGET/WBBeauty"
mkdir -p "$PLUGIN_DIR"
cp "$DIR/WBBeauty.so" "$PLUGIN_DIR/"
cp "$DIR/models/lbfmodel.yaml" "$PLUGIN_DIR/"

echo "插件已安装到: $PLUGIN_DIR"
echo "请完全退出并重启 DaVinci Resolve Studio。"
echo "在 调色页 -> Open FX -> 滤镜 中搜索 'WB Beauty' 即可使用。"
