#!/usr/bin/env python3
"""Generate pronunciation audio for all IELTS cards.

Uses macOS `say` + ffmpeg to produce 8kHz 16-bit mono raw PCM,
then packs everything into a single binary blob with an index header.

Blob format:
  [4 bytes] uint32_t count
  [count × 8 bytes] { uint32_t offset, uint32_t length } index entries
  [variable] raw PCM data for each card, concatenated

Usage:
    python3 gen_audio.py cards_v2.json -o ../main/audio_blob.bin
"""
import argparse
import json
import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


VOICE = "Samantha"
SAMPLE_RATE = 8000
BITS = 16
CHANNELS = 1


def generate_pcm(text: str, tmpdir: str) -> bytes:
    """Generate raw PCM audio for a text string."""
    aiff = os.path.join(tmpdir, "word.aiff")
    pcm = os.path.join(tmpdir, "word.pcm")

    # Clean text: remove parenthetical Chinese, slashes pick first variant
    clean = text.strip()
    # "bike / fish (动词)" → "bike"
    # "close (friends)" → "close"
    # "that often / frequently" → "that often"
    # Remove Chinese in parens
    import re
    clean = re.sub(r'\s*（[^）]*）', '', clean)
    clean = re.sub(r'\s*\([^)]*[一-鿿][^)]*\)', '', clean)
    # Take first alternative if slash-separated
    if ' / ' in clean:
        clean = clean.split(' / ')[0].strip()
    if ' = ' in clean:
        clean = clean.split(' = ')[0].strip()

    abbrevs = {
        r'\bsth\b': 'something', r'\bSTH\b': 'something',
        r'\bsb\b': 'somebody', r'\bSB\b': 'somebody',
        r'\besp\b': 'especially', r'\bESP\b': 'especially',
        r'\beg\b': 'for example', r'\be\.g\.\b': 'for example',
        r'\bvs\b': 'versus', r'\betc\b': 'etcetera',
        r'\badj\b': 'adjective', r'\badv\b': 'adverb',
    }
    for pat, repl in abbrevs.items():
        clean = re.sub(pat, repl, clean, flags=re.IGNORECASE)

    if not clean:
        return b''

    try:
        subprocess.run(
            ["say", "-v", VOICE, "-o", aiff, clean],
            check=True, capture_output=True, timeout=10
        )
        subprocess.run(
            ["ffmpeg", "-y", "-i", aiff,
             "-ar", str(SAMPLE_RATE), "-ac", str(CHANNELS),
             "-f", "s16le", pcm],
            check=True, capture_output=True, timeout=10
        )
        with open(pcm, "rb") as f:
            return f.read()
    except (subprocess.CalledProcessError, subprocess.TimeoutExpired, FileNotFoundError) as e:
        print(f"  WARN: failed for '{clean}': {e}", file=sys.stderr)
        return b''


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("json_file", help="cards_v2.json")
    parser.add_argument("-o", "--output", default="audio_blob.bin")
    args = parser.parse_args()

    with open(args.json_file, "r", encoding="utf-8") as f:
        data = json.load(f)
    cards = data["cards"]

    print(f"Generating audio for {len(cards)} cards...", file=sys.stderr)

    pcm_data = []
    with tempfile.TemporaryDirectory() as tmpdir:
        for i, card in enumerate(cards):
            text = card["front"]
            pcm = generate_pcm(text, tmpdir)
            pcm_data.append(pcm)
            if (i + 1) % 20 == 0 or i == len(cards) - 1:
                print(f"  {i+1}/{len(cards)} done", file=sys.stderr)

    # Build blob
    count = len(pcm_data)
    header_size = 4 + count * 8  # count + index entries
    offset = header_size

    index = []
    for pcm in pcm_data:
        index.append((offset, len(pcm)))
        offset += len(pcm)

    blob = struct.pack("<I", count)
    for off, length in index:
        blob += struct.pack("<II", off, length)
    for pcm in pcm_data:
        blob += pcm

    with open(args.output, "wb") as f:
        f.write(blob)

    total_audio = sum(len(p) for p in pcm_data)
    non_empty = sum(1 for p in pcm_data if p)
    print(f"\nBlob: {len(blob) / 1024:.0f} KB ({len(blob)} bytes)", file=sys.stderr)
    print(f"Audio data: {total_audio / 1024:.0f} KB", file=sys.stderr)
    print(f"Cards with audio: {non_empty}/{count}", file=sys.stderr)
    print(f"Saved to {args.output}", file=sys.stderr)


if __name__ == "__main__":
    main()
