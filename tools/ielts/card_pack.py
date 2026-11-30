#!/usr/bin/env python3
"""
card_pack.py — 把 cards.json 转换成 C 源文件，嵌入固件。

输出：
  card_data.c   — 卡片内容 const 数组（存 flash）
  card_data.h   — 声明 + 卡片数量宏

用法：
    python3 card_pack.py cards.json -o ../main/
"""
import argparse
import json
import os
import sys
from pathlib import Path


def escape_c_string(s: str) -> str:
    return (
        s.replace("\\", "\\\\")
        .replace('"', '\\"')
        .replace("\n", "\\n")
        .replace("\r", "")
        .replace("\t", "\\t")
    )


TYPE_ENUM = {
    "vocab": "CARD_VOCAB",
    "expression": "CARD_EXPRESSION",
    "connector": "CARD_CONNECTOR",
    "grammar": "CARD_GRAMMAR",
    "template": "CARD_TEMPLATE",
    "highlight": "CARD_HIGHLIGHT",
    "quiz": "CARD_QUIZ",
}

DIFF_ENUM = {
    "basic": "DIFF_BASIC",
    "core": "DIFF_CORE",
    "advanced": "DIFF_ADVANCED",
}


def generate_header(card_count: int) -> str:
    return f"""\
#pragma once
#include <stdint.h>
#include <stddef.h>

typedef enum {{
    CARD_VOCAB = 0,
    CARD_EXPRESSION,
    CARD_CONNECTOR,
    CARD_GRAMMAR,
    CARD_TEMPLATE,
    CARD_HIGHLIGHT,
    CARD_QUIZ,
}} card_type_t;

typedef enum {{
    DIFF_BASIC = 0,
    DIFF_CORE,
    DIFF_ADVANCED,
}} card_difficulty_t;

typedef struct {{
    const char *id;
    card_type_t type;
    card_difficulty_t difficulty;
    const char *front;
    const char *back;
    const char *example;
    const char *explanation;
}} card_entry_t;

#define CARD_COUNT {card_count}

extern const card_entry_t g_cards[CARD_COUNT];
"""


def generate_source(cards: list[dict]) -> str:
    lines = [
        '#include "card_data.h"',
        "",
        f"const card_entry_t g_cards[CARD_COUNT] = {{",
    ]

    for c in cards:
        cid = escape_c_string(c["id"])
        ctype = TYPE_ENUM.get(c["type"], "CARD_VOCAB")
        cdiff = DIFF_ENUM.get(c["difficulty"], "DIFF_CORE")
        front = escape_c_string(c["front"])
        back = escape_c_string(c["back"])
        example = escape_c_string(c.get("example", ""))
        explanation = escape_c_string(c.get("explanation", ""))

        lines.append(f'    {{ .id = "{cid}", .type = {ctype}, .difficulty = {cdiff},')
        lines.append(f'      .front = "{front}",')
        lines.append(f'      .back = "{back}",')
        lines.append(f'      .example = "{example}",')
        lines.append(f'      .explanation = "{explanation}" }},')

    lines.append("};")
    lines.append("")
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description="Pack cards.json into C source files")
    parser.add_argument("json_file", help="Input cards.json")
    parser.add_argument("-o", "--output-dir", default=".", help="Output directory for .c/.h")
    args = parser.parse_args()

    with open(args.json_file, "r", encoding="utf-8") as f:
        data = json.load(f)

    cards = data["cards"]

    front_max = max(len(c["front"].encode("utf-8")) for c in cards) if cards else 0
    back_max = max(len(c["back"].encode("utf-8")) for c in cards) if cards else 0
    total_text = sum(
        len(c["front"].encode("utf-8"))
        + len(c["back"].encode("utf-8"))
        + len(c.get("example", "").encode("utf-8"))
        + len(c.get("explanation", "").encode("utf-8"))
        for c in cards
    )

    print(f"Cards: {len(cards)}", file=sys.stderr)
    print(f"Max front: {front_max} bytes, max back: {back_max} bytes", file=sys.stderr)
    print(f"Total text: {total_text / 1024:.1f} KB", file=sys.stderr)

    os.makedirs(args.output_dir, exist_ok=True)

    h_path = os.path.join(args.output_dir, "card_data.h")
    c_path = os.path.join(args.output_dir, "card_data.c")

    with open(h_path, "w", encoding="utf-8") as f:
        f.write(generate_header(len(cards)))

    with open(c_path, "w", encoding="utf-8") as f:
        f.write(generate_source(cards))

    h_size = os.path.getsize(h_path)
    c_size = os.path.getsize(c_path)
    print(f"Written: {h_path} ({h_size} bytes)", file=sys.stderr)
    print(f"Written: {c_path} ({c_size / 1024:.1f} KB)", file=sys.stderr)


if __name__ == "__main__":
    main()
