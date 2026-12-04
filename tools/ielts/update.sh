#!/bin/bash
# IELTS 工牌一键更新脚本
# 用法: ./update.sh          — 全流程（提取+音频+字体+编译+刷固件）
#       ./update.sh --no-audio — 跳过音频生成（快速更新卡片内容）
#       ./update.sh --no-flash — 只编译不刷
#       ./update.sh --init    — 首次刷机（含 bootloader + 分区表，会清进度）
set -euo pipefail

PROJ_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
TOOLS_DIR="$PROJ_DIR/tools/ielts"
MAIN_DIR="$PROJ_DIR/main"
VENV="/tmp/ielts-env"
FONT_TTF="/Library/Fonts/Arial Unicode.ttf"
IDF_PATH="$HOME/esp/esp-idf-v5.5.3"

SKIP_AUDIO=false
SKIP_FLASH=false
FULL_FLASH=false
for arg in "$@"; do
    case "$arg" in
        --no-audio) SKIP_AUDIO=true ;;
        --no-flash) SKIP_FLASH=true ;;
        --init)     FULL_FLASH=true ;;
    esac
done

echo "================================================"
echo "  IELTS 工牌一键更新"
echo "================================================"
echo ""

# 0. 检查虚拟环境
if [ ! -d "$VENV" ]; then
    echo "[0] 创建 Python 虚拟环境..."
    python3 -m venv "$VENV"
    "$VENV/bin/pip" install -q python-docx python-pptx
fi

# 1. 提取卡片
echo "[1/6] 提取课件卡片..."
"$VENV/bin/python" "$TOOLS_DIR/extract_cards_v2.py"
CARD_COUNT=$(python3 -c "import json; print(json.load(open('$TOOLS_DIR/cards_v2.json'))['stats']['total'])")
echo "  → $CARD_COUNT 张卡片"
echo ""

# 2. 打包成 C 代码
echo "[2/6] 打包 card_data.c..."
python3 "$TOOLS_DIR/card_pack.py" "$TOOLS_DIR/cards_v2.json" -o "$MAIN_DIR/"
echo ""

# 3. 生成音频
if [ "$SKIP_AUDIO" = false ]; then
    echo "[3/6] 生成发音音频（约2-3分钟）..."
    python3 "$TOOLS_DIR/gen_audio.py" "$TOOLS_DIR/cards_v2.json" -o "$MAIN_DIR/audio_blob.bin"
else
    echo "[3/6] 跳过音频（--no-audio）"
fi
echo ""

# 4. 更新字体
echo "[4/6] 更新字体..."
python3 "$TOOLS_DIR/regen_font.py" "$MAIN_DIR" "$FONT_TTF"
echo ""

# 5. 编译
echo "[5/6] 编译固件..."
source "$IDF_PATH/export.sh" > /dev/null 2>&1
cd "$PROJ_DIR"
idf.py build 2>&1 | tail -3
echo ""

# 6. 刷固件
if [ "$SKIP_FLASH" = false ]; then
    PORT=$(ls /dev/cu.usbmodem* 2>/dev/null | head -1 || true)
    if [ -z "$PORT" ]; then
        echo "[6/6] 未检测到设备，跳过刷固件"
        echo "  连接后手动: idf.py -p /dev/cu.usbmodemXXXX app-flash"
    else
        if [ "$FULL_FLASH" = true ]; then
            echo "[6/6] 首次刷机（含 bootloader）→ $PORT ..."
            idf.py -p "$PORT" flash 2>&1 | tail -3
        else
            echo "[6/6] 刷固件 → $PORT （仅 app，保留学习进度）..."
            idf.py -p "$PORT" app-flash 2>&1 | tail -3
        fi
    fi
else
    echo "[6/6] 跳过刷固件（--no-flash）"
fi

echo ""
echo "================================================"
echo "  完成！$CARD_COUNT 张卡片"
echo "================================================"
