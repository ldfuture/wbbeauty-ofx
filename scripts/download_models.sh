#!/usr/bin/env bash
# ============================================================================
# download_models.sh - 下载美颜所需的关键点模型
# 下载 Facemark LBF 68 点模型到 models/ 目录
# ============================================================================

set -e
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MODEL_DIR="$SCRIPT_DIR/../models"
mkdir -p "$MODEL_DIR"

echo "=== 下载 Facemark LBF 68 点模型 ==="
# lbfmodel.yaml 来自 OpenCV 社区 GSOC2017 项目（约 54MB）
URL="https://raw.githubusercontent.com/kurnianggoro/GSOC2017/master/data/lbfmodel.yaml"

if command -v curl >/dev/null 2>&1; then
    curl -L --progress-bar "$URL" -o "$MODEL_DIR/lbfmodel.yaml"
elif command -v wget >/dev/null 2>&1; then
    wget --progress=dot:giga "$URL" -O "$MODEL_DIR/lbfmodel.yaml"
else
    echo "错误: 需要 curl 或 wget" >&2
    exit 1
fi

# 校验
if [ -s "$MODEL_DIR/lbfmodel.yaml" ]; then
    SIZE=$(wc -c < "$MODEL_DIR/lbfmodel.yaml")
    echo "下载完成: $MODEL_DIR/lbfmodel.yaml ($SIZE 字节)"
    echo ""
    echo "使用方法：在达芬奇插件「高级设置 → LBF模型路径」填入以下绝对路径："
    echo "  $MODEL_DIR/lbfmodel.yaml"
else
    echo "错误: 模型文件为空，请检查网络" >&2
    exit 1
fi
