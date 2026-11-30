#!/usr/bin/env python3
"""IELTS card extractor v2 — structure-aware, context-rich.

Reads courseware from ~/Desktop/留学/雅思/ and produces cards.json
with clean, contextual flashcards grouped by source and topic.
"""
import json, re, os, sys
from pathlib import Path

COURSEWARE_DIR = Path.home() / "Desktop/留学/雅思"

cards = []
card_id = 0

def add_card(type_, front, back, example="", explanation="", source="", topic="", difficulty="core"):
    global card_id
    card_id += 1
    # Clean up whitespace
    front = re.sub(r'\s+', ' ', front).strip()
    back = re.sub(r'\s+', ' ', back).strip()
    example = re.sub(r'\s+', ' ', example).strip()
    explanation = re.sub(r'\s+', ' ', explanation).strip()
    if not front or not back:
        return
    if len(front) < 2 or len(back) < 2:
        return
    cards.append({
        "id": f"c_{card_id:04d}",
        "type": type_,
        "difficulty": difficulty,
        "front": front,
        "back": back,
        "example": example,
        "explanation": explanation,
        "source": source,
        "topic": topic,
    })


def parse_99sentences(filepath):
    """Parse 口语99句_学习版.md — well-structured numbered sentences + vocab tables."""
    with open(filepath, 'r') as f:
        text = f.read()

    current_topic = ""
    source = "口语99句"

    sections = re.split(r'###\s+', text)

    for section in sections[1:]:
        topic_match = re.match(r'(.+?)（', section)
        if topic_match:
            current_topic = topic_match.group(1).strip()

        # 1) Collect all numbered sentences (cleaned of markdown bold)
        sentences = []
        sent_pattern = r'(\d+)\.\s+(.+?)(?=\n\d+\.|\n\||\n###|\n---|\Z)'
        for m in re.finditer(sent_pattern, section, re.DOTALL):
            num = m.group(1)
            raw = m.group(2).strip()
            clean = re.sub(r'\*\*([^*]+)\*\*', r'\1', raw)
            clean = re.sub(r'\s+', ' ', clean).strip()
            sentences.append((num, clean))

        def find_example(expr):
            """Find a sentence containing this expression."""
            expr_lower = expr.lower()
            for num, sent in sentences:
                if expr_lower in sent.lower():
                    return sent[:200]
            # Try matching individual words for multi-word expressions
            words = [w for w in expr_lower.split() if len(w) > 3]
            if words:
                for num, sent in sentences:
                    sl = sent.lower()
                    if all(w in sl for w in words):
                        return sent[:200]
            return ""

        # 2) Process vocab tables — each entry gets an example sentence
        table_rows = re.findall(r'\|\s*(.+?)\s*\|\s*(.+?)\s*\|', section)
        for expr, meaning in table_rows:
            expr = expr.strip()
            meaning = meaning.strip()
            if expr in ('表达', '---', '词/短语', '单词/短语', '词汇', '英文'):
                continue
            if meaning in ('意思', '---', '中文', '释义', '含义'):
                continue

            parts = re.split(r'\s*=\s*', expr)
            main_expr = parts[0].strip()

            synonyms = ""
            if len(parts) > 1:
                synonyms = "同义: " + " = ".join(p.strip() for p in parts)

            # Find example sentence from numbered sentences above
            example = find_example(main_expr)
            if not example and len(parts) > 1:
                for p in parts[1:]:
                    example = find_example(p.strip())
                    if example:
                        break

            add_card(
                type_="vocab",
                front=main_expr,
                back=meaning,
                example=example,
                explanation=synonyms,
                source=source,
                topic=current_topic,
            )


def parse_docx_vocab_tables(filepath, source_name):
    """Extract vocabulary ONLY from docx tables — skip free text to avoid noise."""
    try:
        from docx import Document
    except ImportError:
        print(f"  SKIP {filepath.name}: python-docx not installed", file=sys.stderr)
        return

    doc = Document(str(filepath))

    # Header keywords for column role detection
    EN_KEYS = ['英', 'english', 'word', 'phrase', '表达', '单词', '短语',
               '词汇', '原文', '课堂上说']
    ZH_KEYS = ['中', 'chinese', '含义', '释义', '意思', '词性']
    EX_KEYS = ['例句', 'example', '用法', '搭配', '易错', '提示', '地道例句',
               '记忆', 'hook', 'mistake', '改为']
    # Tables to skip (exercises, answers, tasks)
    SKIP_HEADERS = ['题号', '答案', '#', '优先级', '任务', '环节', '完成标准',
                    '中文提示', '你的答案']

    for table in doc.tables:
        if len(table.rows) < 2:
            continue
        header = [cell.text.strip().lower() for cell in table.rows[0].cells]

        # Skip exercise/task tables
        if any(any(sk in h for sk in SKIP_HEADERS) for h in header):
            continue

        # Find column roles
        en_col = zh_col = ex_col = -1
        for ci, h in enumerate(header):
            if en_col < 0 and any(k in h for k in EN_KEYS):
                en_col = ci
            elif zh_col < 0 and any(k in h for k in ZH_KEYS):
                zh_col = ci
            elif ex_col < 0 and any(k in h for k in EX_KEYS):
                ex_col = ci

        # For correction tables: "课堂上说的（需改）" | "改为" | "问题类型"
        if en_col < 0:
            for ci, h in enumerate(header):
                if '改为' in h:
                    en_col = ci  # the corrected version is what to learn
                    # find the error column for context
                    for ci2, h2 in enumerate(header):
                        if '课堂' in h2 or '需改' in h2:
                            ex_col = ci2
                    break

        if en_col < 0 or zh_col < 0:
            # Try: 3-col vocab table where col0=en, col1=zh, col2=example
            ncols = len(header)
            if ncols >= 2:
                # Heuristic: check first data row
                row1 = [cell.text.strip() for cell in table.rows[1].cells]
                if len(row1) >= 2:
                    has_en_0 = bool(re.search(r'[a-zA-Z]{2,}', row1[0]))
                    has_zh_1 = bool(re.search(r'[一-鿿]', row1[1]))
                    if has_en_0 and has_zh_1 and en_col < 0:
                        en_col = 0
                        zh_col = 1
                        if ncols >= 3:
                            ex_col = 2

        if en_col < 0 or zh_col < 0:
            continue

        for row in table.rows[1:]:
            cells = [cell.text.strip() for cell in row.cells]
            if en_col >= len(cells) or zh_col >= len(cells):
                continue

            front = cells[en_col].strip()
            back = cells[zh_col].strip()
            example = cells[ex_col].strip() if ex_col >= 0 and ex_col < len(cells) else ""

            # Clean up: remove star markers
            front = re.sub(r'^[★☆\s]+', '', front).strip()

            if not front or not back:
                continue
            if len(front) < 2 or len(back) < 2:
                continue

            # Determine card type
            card_type = "vocab"
            if len(front.split()) > 4:
                card_type = "expression"

            add_card(
                type_=card_type,
                front=front,
                back=back,
                example=example,
                source=source_name,
                topic="",
            )


def parse_pptx(filepath, source_name):
    """Extract vocabulary and key expressions from pptx slides."""
    try:
        from pptx import Presentation
    except ImportError:
        print(f"  SKIP {filepath.name}: python-pptx not installed", file=sys.stderr)
        return

    prs = Presentation(str(filepath))
    for slide_num, slide in enumerate(prs.slides, 1):
        texts = []
        for shape in slide.shapes:
            if shape.has_text_frame:
                for para in shape.text_frame.paragraphs:
                    t = para.text.strip()
                    if t:
                        texts.append(t)

        full = '\n'.join(texts)

        # Extract from slide tables
        for shape in slide.shapes:
            if shape.has_table:
                table = shape.table
                header = [table.cell(0, c).text.strip() for c in range(len(table.columns))]
                en_col = zh_col = -1
                for ci, h in enumerate(header):
                    if any(k in h.lower() for k in ['英', 'word', '表达', 'phrase']):
                        en_col = ci
                    if any(k in h.lower() for k in ['中', '释义', '意思', 'meaning']):
                        zh_col = ci

                if en_col >= 0 and zh_col >= 0:
                    for r in range(1, len(table.rows)):
                        front = table.cell(r, en_col).text.strip()
                        back = table.cell(r, zh_col).text.strip()
                        if front and back:
                            add_card(
                                type_="vocab",
                                front=front,
                                back=back,
                                source=source_name,
                                topic=f"Slide {slide_num}",
                            )


def deduplicate():
    """Remove duplicate cards by front text."""
    global cards
    seen = {}
    unique = []
    for c in cards:
        key = c['front'].lower().strip()
        if key not in seen:
            seen[key] = True
            unique.append(c)
    cards = unique


def main():
    print("=== IELTS Card Extractor v2 ===\n")

    # 1. Parse 口语99句 (best structured)
    path_99 = COURSEWARE_DIR / "speaking/口语99句_学习版.md"
    if path_99.exists():
        print(f"Parsing: {path_99.name}")
        parse_99sentences(str(path_99))
        print(f"  → {len(cards)} cards so far")

    # 2. Parse all docx files
    for docx_path in sorted(COURSEWARE_DIR.rglob("*.docx")):
        if '纠正版' in str(docx_path) or '课程总结' in str(docx_path):
            continue  # skip corrected versions and summaries (may have duplicates)
        if docx_path.name.startswith('.~'):
            continue  # skip temp files
        print(f"Parsing: {docx_path.relative_to(COURSEWARE_DIR)}")
        source = docx_path.stem
        parse_docx_vocab_tables(docx_path, source)
        print(f"  → {len(cards)} cards so far")

    # 3. Parse all pptx files
    for pptx_path in sorted(COURSEWARE_DIR.rglob("*.pptx")):
        if '纠正版' in str(pptx_path):
            continue
        print(f"Parsing: {pptx_path.relative_to(COURSEWARE_DIR)}")
        source = pptx_path.stem
        parse_pptx(pptx_path, source)
        print(f"  → {len(cards)} cards so far")

    # Deduplicate
    before = len(cards)
    deduplicate()
    print(f"\nDeduplicated: {before} → {len(cards)}")

    # Renumber IDs
    for i, c in enumerate(cards):
        c['id'] = f"c_{i+1:04d}"

    # Stats
    types = {}
    sources = {}
    for c in cards:
        types[c['type']] = types.get(c['type'], 0) + 1
        sources[c['source']] = sources.get(c['source'], 0) + 1

    print(f"\n=== Final: {len(cards)} cards ===")
    print("By type:", types)
    print("By source:", sources)

    # Save
    out_path = Path(__file__).parent / "cards_v2.json"
    with open(out_path, 'w', encoding='utf-8') as f:
        json.dump({"cards": cards, "stats": {"total": len(cards), "types": types, "sources": sources}}, f, ensure_ascii=False, indent=2)
    print(f"\nSaved to {out_path}")


if __name__ == '__main__':
    main()
