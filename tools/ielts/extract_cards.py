#!/usr/bin/env python3
"""
extract_cards.py — 从雅思课件提取闪卡数据，输出统一 JSON。

支持格式：.md / .docx / .pptx / .pdf（文本层）
输出：cards.json，每张卡包含 front/back/example/explanation/type/difficulty/source

用法：
    python3 extract_cards.py ~/Desktop/留学/雅思/ -o cards.json
"""
import argparse
import json
import os
import re
import sys
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

CARD_TYPES = ["vocab", "expression", "connector", "grammar", "template", "highlight", "quiz"]
DIFFICULTY = ["basic", "core", "advanced"]


def extract_text_from_docx(path: str) -> str:
    ns = {"w": "http://schemas.openxmlformats.org/wordprocessingml/2006/main"}
    paragraphs = []
    with zipfile.ZipFile(path) as z:
        with z.open("word/document.xml") as f:
            tree = ET.parse(f)
    for p in tree.iter("{http://schemas.openxmlformats.org/wordprocessingml/2006/main}p"):
        texts = []
        for r in p.iter("{http://schemas.openxmlformats.org/wordprocessingml/2006/main}r"):
            for t in r.iter("{http://schemas.openxmlformats.org/wordprocessingml/2006/main}t"):
                if t.text:
                    texts.append(t.text)
        line = "".join(texts).strip()
        if line:
            paragraphs.append(line)
    return "\n".join(paragraphs)


def extract_text_from_pptx(path: str) -> str:
    ns_a = "http://schemas.openxmlformats.org/drawingml/2006/main"
    paragraphs = []
    with zipfile.ZipFile(path) as z:
        slide_names = sorted(
            n for n in z.namelist()
            if n.startswith("ppt/slides/slide") and n.endswith(".xml")
        )
        for sn in slide_names:
            with z.open(sn) as f:
                tree = ET.parse(f)
            for p in tree.iter(f"{{{ns_a}}}p"):
                texts = []
                for r in p.iter(f"{{{ns_a}}}r"):
                    for t in r.iter(f"{{{ns_a}}}t"):
                        if t.text:
                            texts.append(t.text)
                line = "".join(texts).strip()
                if line:
                    paragraphs.append(line)
    return "\n".join(paragraphs)


def read_text_file(path: str) -> str:
    with open(path, "r", encoding="utf-8") as f:
        return f.read()


def load_courseware_text(path: str) -> str:
    ext = Path(path).suffix.lower()
    if ext == ".md":
        return read_text_file(path)
    elif ext == ".docx":
        return extract_text_from_docx(path)
    elif ext == ".pptx":
        return extract_text_from_pptx(path)
    elif ext == ".txt":
        return read_text_file(path)
    else:
        return ""


# ---------------------------------------------------------------------------
# 词汇表提取：匹配 "英文 | 中文释义" 或 "英文 — 中文" 等常见格式
# ---------------------------------------------------------------------------

RE_VOCAB_TABLE = re.compile(
    r"(?P<en>[A-Za-z][A-Za-z\s\-']{1,40})"
    r"\s*[|｜—–\-:：]\s*"
    r"(?P<cn>[一-鿿][一-鿿\w\s,，、;；/（）()\.·]{0,80})",
    re.UNICODE,
)

RE_SENTENCE_PAIR = re.compile(
    r"(?P<en>[A-Z][^。？！\n]{8,120}[.?!])"
    r"\s*[-–—\n]\s*"
    r"(?P<cn>[一-鿿][^\n]{4,120}[。？！]?)",
    re.UNICODE,
)

RE_MD_VOCAB_ROW = re.compile(
    r"\|\s*(?P<en>[A-Za-z][A-Za-z\s\-']+?)\s*\|\s*(?P<cn>[一-鿿][^\|]{1,80}?)\s*\|",
    re.UNICODE,
)

RE_EXPRESSION_BLOCK = re.compile(
    r"###?\s*\d+[.、]\s*(?P<en>[A-Z][^\n]{5,100})\n"
    r"[-\s]*(?P<cn>[一-鿿][^\n]{3,80})",
    re.UNICODE | re.MULTILINE,
)

RE_GRAMMAR_NOTE = re.compile(
    r"(?:Grammar|语法|句型|结构)[：:]\s*(?P<note>[^\n]{10,200})",
    re.UNICODE | re.IGNORECASE,
)

RE_TF_QUESTION = re.compile(
    r"(?P<q>\d+[.)]\s*[A-Z][^\n]{15,200})\s*"
    r"(?:TRUE|FALSE|NOT GIVEN|T|F|NG)",
    re.UNICODE | re.IGNORECASE,
)


def classify_difficulty(word: str) -> str:
    common_basic = {
        "time", "place", "people", "feel", "work", "school", "home", "food",
        "day", "week", "year", "good", "bad", "big", "small", "new", "old",
        "want", "need", "like", "think", "know", "see", "come", "go", "make",
        "take", "give", "tell", "say", "get", "put", "use", "find", "try",
        "close", "next", "such", "hard", "treat", "while", "since",
    }
    word_lower = word.strip().lower().split()[0] if word.strip() else ""
    if word_lower in common_basic or len(word_lower) <= 4:
        return "basic"
    if len(word_lower) >= 10:
        return "advanced"
    return "core"


def extract_vocab_cards(text: str, source: str) -> list[dict]:
    cards = []
    seen = set()

    for m in RE_MD_VOCAB_ROW.finditer(text):
        en = m.group("en").strip()
        cn = m.group("cn").strip()
        if en.lower() in ("词汇", "word", "vocabulary", "expression", "---"):
            continue
        key = en.lower()
        if key in seen:
            continue
        seen.add(key)
        cards.append({
            "type": "vocab",
            "difficulty": classify_difficulty(en),
            "front": en,
            "back": cn,
            "example": "",
            "explanation": "",
            "source": source,
        })

    for m in RE_VOCAB_TABLE.finditer(text):
        en = m.group("en").strip()
        cn = m.group("cn").strip()
        key = en.lower()
        if key in seen or len(en) < 2:
            continue
        if en.lower() in ("the", "a", "an", "is", "are", "was", "were", "词汇", "word"):
            continue
        seen.add(key)
        cards.append({
            "type": "vocab",
            "difficulty": classify_difficulty(en),
            "front": en,
            "back": cn,
            "example": "",
            "explanation": "",
            "source": source,
        })

    return cards


def extract_expression_cards(text: str, source: str) -> list[dict]:
    cards = []
    seen = set()

    for m in RE_EXPRESSION_BLOCK.finditer(text):
        en = m.group("en").strip().rstrip(".")
        cn = m.group("cn").strip()
        key = en.lower()[:40]
        if key in seen:
            continue
        seen.add(key)
        cards.append({
            "type": "expression",
            "difficulty": "core",
            "front": en,
            "back": cn,
            "example": "",
            "explanation": "",
            "source": source,
        })

    return cards


def extract_sentence_cards(text: str, source: str) -> list[dict]:
    cards = []
    seen = set()

    for m in RE_SENTENCE_PAIR.finditer(text):
        en = m.group("en").strip()
        cn = m.group("cn").strip()
        key = en.lower()[:50]
        if key in seen:
            continue
        seen.add(key)
        cards.append({
            "type": "template",
            "difficulty": "core",
            "front": en,
            "back": cn,
            "example": "",
            "explanation": "",
            "source": source,
        })

    return cards


def extract_grammar_cards(text: str, source: str) -> list[dict]:
    cards = []
    seen = set()

    for m in RE_GRAMMAR_NOTE.finditer(text):
        note = m.group("note").strip()
        key = note[:40].lower()
        if key in seen:
            continue
        seen.add(key)
        cards.append({
            "type": "grammar",
            "difficulty": "core",
            "front": note,
            "back": "",
            "example": "",
            "explanation": "",
            "source": source,
        })

    return cards


def extract_quiz_cards(text: str, source: str) -> list[dict]:
    cards = []
    for m in RE_TF_QUESTION.finditer(text):
        q = m.group("q").strip()
        cards.append({
            "type": "quiz",
            "difficulty": "core",
            "front": q,
            "back": "",
            "example": "",
            "explanation": "",
            "source": source,
        })
    return cards


def enrich_with_context(cards: list[dict], text: str) -> list[dict]:
    """Try to find example sentences and explanations near each card's word."""
    lines = text.split("\n")
    word_line_map: dict[str, list[int]] = {}
    for i, line in enumerate(lines):
        for card in cards:
            if card["type"] == "vocab" and card["front"].lower() in line.lower():
                word_line_map.setdefault(card["front"].lower(), []).append(i)

    for card in cards:
        if card["type"] != "vocab" or card["example"]:
            continue
        key = card["front"].lower()
        if key not in word_line_map:
            continue
        for li in word_line_map[key]:
            window = lines[max(0, li - 2): li + 5]
            for wl in window:
                wl_stripped = wl.strip()
                if (
                    len(wl_stripped) > 20
                    and key in wl_stripped.lower()
                    and wl_stripped[0].isupper()
                    and any(wl_stripped.endswith(p) for p in (".", "?", "!"))
                ):
                    card["example"] = wl_stripped
                    break
            if card["example"]:
                break

    return cards


def assign_ids(cards: list[dict]) -> list[dict]:
    type_counters: dict[str, int] = {}
    prefix_map = {
        "vocab": "v", "expression": "ex", "connector": "cn",
        "grammar": "gr", "template": "tp", "highlight": "hl", "quiz": "qz",
    }
    for card in cards:
        t = card["type"]
        prefix = prefix_map.get(t, "xx")
        type_counters[t] = type_counters.get(t, 0) + 1
        card["id"] = f"{prefix}_{type_counters[t]:04d}"
    return cards


def deduplicate(cards: list[dict]) -> list[dict]:
    seen: set[str] = set()
    out = []
    for card in cards:
        key = (card["type"], card["front"].lower().strip())
        if key in seen:
            continue
        seen.add(key)
        out.append(card)
    return out


def scan_courseware(root: str) -> list[dict]:
    all_cards: list[dict] = []
    root_path = Path(root)
    supported = {".md", ".docx", ".pptx", ".txt"}

    for dirpath, _, filenames in os.walk(root):
        for fn in sorted(filenames):
            fp = os.path.join(dirpath, fn)
            ext = Path(fn).suffix.lower()
            if ext not in supported:
                continue
            if fn.startswith(".") or fn.startswith("~"):
                continue

            rel = os.path.relpath(fp, root)
            print(f"  scanning: {rel}", file=sys.stderr)

            try:
                text = load_courseware_text(fp)
            except Exception as e:
                print(f"  [WARN] skip {rel}: {e}", file=sys.stderr)
                continue

            if not text.strip():
                continue

            file_cards = []
            file_cards.extend(extract_vocab_cards(text, rel))
            file_cards.extend(extract_expression_cards(text, rel))
            file_cards.extend(extract_sentence_cards(text, rel))
            file_cards.extend(extract_grammar_cards(text, rel))
            file_cards.extend(extract_quiz_cards(text, rel))
            file_cards = enrich_with_context(file_cards, text)

            print(f"    → {len(file_cards)} cards", file=sys.stderr)
            all_cards.extend(file_cards)

    all_cards = deduplicate(all_cards)
    all_cards = assign_ids(all_cards)
    return all_cards


def main():
    parser = argparse.ArgumentParser(description="Extract IELTS flashcards from courseware")
    parser.add_argument("courseware_dir", help="Root directory of courseware files")
    parser.add_argument("-o", "--output", default="cards.json", help="Output JSON path")
    args = parser.parse_args()

    if not os.path.isdir(args.courseware_dir):
        print(f"Error: {args.courseware_dir} is not a directory", file=sys.stderr)
        sys.exit(1)

    print(f"Scanning courseware in: {args.courseware_dir}", file=sys.stderr)
    cards = scan_courseware(args.courseware_dir)

    stats: dict[str, int] = {}
    for c in cards:
        stats[c["type"]] = stats.get(c["type"], 0) + 1

    print(f"\nTotal: {len(cards)} cards", file=sys.stderr)
    for t, n in sorted(stats.items()):
        print(f"  {t}: {n}", file=sys.stderr)

    diff_stats: dict[str, int] = {}
    for c in cards:
        diff_stats[c["difficulty"]] = diff_stats.get(c["difficulty"], 0) + 1
    for d, n in sorted(diff_stats.items()):
        print(f"  [{d}]: {n}", file=sys.stderr)

    with open(args.output, "w", encoding="utf-8") as f:
        json.dump({"cards": cards, "stats": stats}, f, ensure_ascii=False, indent=2)

    print(f"\nWritten to: {args.output}", file=sys.stderr)


if __name__ == "__main__":
    main()
