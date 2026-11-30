#!/usr/bin/env python3
"""Regenerate font_cjk_16.c with all non-ASCII chars from card_data.c + card_render.c."""
import os
import re
import subprocess
import sys


def main():
    if len(sys.argv) < 3:
        print(f"Usage: {sys.argv[0]} <main_dir> <font_ttf>", file=sys.stderr)
        sys.exit(1)

    main_dir = sys.argv[1]
    font_ttf = sys.argv[2]

    text = ""
    for fn in ["card_data.c", "card_render.c"]:
        path = os.path.join(main_dir, fn)
        if os.path.exists(path):
            with open(path) as f:
                text += f.read()

    strings = re.findall(r'"((?:[^"\\\n]|\\.)*)"', text)
    all_text = "".join(strings)
    chars = sorted(set(c for c in all_text if ord(c) > 0x7E))

    print(f"  {len(chars)} 个非 ASCII 字符", file=sys.stderr)

    output = os.path.join(main_dir, "font_cjk_16.c")

    # Retry loop: remove characters the font doesn't support
    remaining = list(chars)
    for attempt in range(5):
        hex_ranges = ",".join(f"0x{ord(c):04X}" for c in remaining)
        result = subprocess.run([
            "npx", "lv_font_conv",
            "--bpp", "4",
            "--size", "16",
            "--no-compress",
            "--font", font_ttf,
            "--range", f"0x20-0x7E,{hex_ranges}",
            "--format", "lvgl",
            "-o", output,
            "--lv-include", "lvgl.h",
        ], capture_output=True, text=True)

        if result.returncode == 0:
            break

        # Parse missing char from error: "range 0xNNNN-0xNNNN"
        m = re.search(r'range 0x([0-9a-fA-F]+)', result.stderr)
        if m:
            bad = int(m.group(1), 16)
            remaining = [c for c in remaining if ord(c) != bad]
            print(f"  跳过字体缺失字符 U+{bad:04X}, 重试...", file=sys.stderr)
        else:
            print(f"  字体生成失败: {result.stderr}", file=sys.stderr)
            sys.exit(1)
    else:
        print(f"  字体生成失败（多次重试）", file=sys.stderr)
        sys.exit(1)

    size_kb = os.path.getsize(output) / 1024
    print(f"  font_cjk_16.c 已更新 ({size_kb:.0f} KB)", file=sys.stderr)


if __name__ == "__main__":
    main()
