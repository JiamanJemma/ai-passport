#!/bin/bash
# 监控雅思课件文件夹，发现新文件时发 macOS 通知
# 由 launchd 在文件夹变化时触发
set -euo pipefail

WATCH_DIR="$HOME/Desktop/留学/雅思"
SNAPSHOT="$HOME/.cache/ielts-watcher/known_files.txt"
TOOLS_DIR="$(cd "$(dirname "$0")" && pwd)"

mkdir -p "$(dirname "$SNAPSHOT")"

# 获取当前所有课件文件
current=$(find "$WATCH_DIR" -type f \( -name '*.docx' -o -name '*.pptx' -o -name '*.md' \) \
    ! -path '*/纠正版/*' ! -path '*/.*' | sort)

# 首次运行：建立快照，不报警
if [ ! -f "$SNAPSHOT" ]; then
    echo "$current" > "$SNAPSHOT"
    echo "首次运行，已记录 $(echo "$current" | wc -l | tr -d ' ') 个文件"
    exit 0
fi

known=$(cat "$SNAPSHOT")

# 找新增文件
new_files=$(comm -13 <(echo "$known") <(echo "$current") || true)

if [ -z "$new_files" ]; then
    exit 0
fi

count=$(echo "$new_files" | wc -l | tr -d ' ')
first=$(basename "$(echo "$new_files" | head -1)")

# 更新快照
echo "$current" > "$SNAPSHOT"

# 发 macOS 通知
osascript -e "display notification \"发现 ${count} 个新课件：${first}\" with title \"IELTS 工牌\" subtitle \"可运行 update.sh 更新卡片\""

# 写日志
echo "[$(date '+%Y-%m-%d %H:%M')] 新课件 ×${count}: $(echo "$new_files" | tr '\n' ', ')" \
    >> "$HOME/.cache/ielts-watcher/watcher.log"
