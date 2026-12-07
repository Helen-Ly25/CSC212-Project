"""
Splits .txt files fixed into a fixed number of smaller, .txt files to use as
"originals" for the duplicate-finder dataset.

How it splits:
    Each source file is cut into chunks of about -- lines. A chunk does
    not end at exactly that line; it continues to the next blank line, so
    chunks end at natural breaks instead of mid-sentence. If no blank line
    appears within 1.5x --lines, it cuts anyway.

Cleanup (so the originals really are unique):
    - Chunks with fewer than --min-words words are dropped (mostly blank).
    - Exact repeats are dropped (spacing and letter case ignored). Email text
      repeats a lot: quoted replies, forwards, signatures, disclaimers.

Choosing the files:
    From the unique chunks, --count are picked at random (with --seed, so the
    same command always picks the same chunks), spread across all source files.

Output:
    <output_dir>/<source name>_chunk_00000.txt ...
        e.g. enronsent00.txt -> enronsent00_chunk_00000.txt, enronsent00_chunk_00003.txt, ...
        The chunk number is the chunk's position in its source file, starting
        at 0, so numbers can have gaps where chunks were dropped or not picked.
    <output_dir>/manifest.csv   which source file and lines each chunk came from

Usage:
    python split_txt.py <input_dir> <output_dir>
    python split_txt.py <input_dir> <output_dir> --count 23537 --lines 80
    python split_txt.py <input_dir> <output_dir> --lines auto

With --lines auto (the default), the chunk length is chosen from the total
number of lines so that about --count chunks come out, with some spare to
cover the ones removed during cleanup.
"""

import argparse
import csv
import hashlib
import os
import random
import sys

SPARE_FACTOR = 1.25   # with --lines auto, aim for 25% more chunks than needed


def list_txt_files(input_dir):
    """All .txt files directly inside input_dir, sorted by name."""
    return sorted(
        os.path.join(input_dir, name)
        for name in os.listdir(input_dir)
        if name.lower().endswith(".txt") and os.path.isfile(os.path.join(input_dir, name))
    )


def read_lines(path):
    # errors="replace": a few odd bytes in old email text shouldn't stop the run.
    with open(path, encoding="utf-8", errors="replace") as f:
        return f.read().splitlines()


def chunk_lines(lines, target):
    """Yield (start, end) line ranges of about `target` lines, ending at a blank line."""
    hard_max = max(target + 1, int(target * 1.5))
    n = len(lines)
    start = 0
    while start < n:
        # Skip blank lines at the start of a chunk.
        while start < n and not lines[start].strip():
            start += 1
        if start >= n:
            break

        end = min(start + target, n)
        # Continue to the next blank line (natural break), up to the hard max.
        limit = min(start + hard_max, n)
        while end < limit and lines[end].strip():
            end += 1
        yield start, end
        start = end


def normalized_hash(text):
    """Hash that ignores spacing and letter case, for finding repeats."""
    normalized = " ".join(text.lower().split())
    return hashlib.sha256(normalized.encode("utf-8")).hexdigest()


def main():
    parser = argparse.ArgumentParser(
        description="Split large .txt files into unique, smaller .txt files.")
    parser.add_argument("input_dir", help="folder with the source .txt files")
    parser.add_argument("output_dir", help="folder to create for the chunks (must be empty or new)")
    parser.add_argument("--count", type=int, default=23537,
                        help="number of chunks to write (default 23537)")
    parser.add_argument("--lines", default="auto",
                        help="target lines per chunk, or 'auto' (default)")
    parser.add_argument("--min-words", type=int, default=20,
                        help="drop chunks with fewer words than this (default 20)")
    parser.add_argument("--seed", type=int, default=42,
                        help="random seed for choosing chunks (default 42)")
    args = parser.parse_args()

    if not os.path.isdir(args.input_dir):
        print(f"Error: '{args.input_dir}' is not a directory.", file=sys.stderr)
        return 1
    if os.path.isdir(args.output_dir) and os.listdir(args.output_dir):
        print(f"Error: '{args.output_dir}' already exists and is not empty.", file=sys.stderr)
        return 1

    sources = list_txt_files(args.input_dir)
    if not sources:
        print(f"No .txt files found in '{args.input_dir}'.", file=sys.stderr)
        return 1

    print(f"Reading {len(sources)} source file(s)...")
    all_lines = {path: read_lines(path) for path in sources}
    total_lines = sum(len(v) for v in all_lines.values())

    # ---- Decide chunk length ----
    if args.lines == "auto":
        target = max(5, int(total_lines / (args.count * SPARE_FACTOR)))
    else:
        try:
            target = int(args.lines)
        except ValueError:
            print("Error: --lines must be a number or 'auto'.", file=sys.stderr)
            return 1
        if target < 1:
            print("Error: --lines must be at least 1.", file=sys.stderr)
            return 1
    print(f"Total lines: {total_lines:,}. Target chunk length: about {target} lines.")

    # ---- Cut, filter and de-duplicate ----
    seen = set()
    unique_chunks = []   # (source path, chunk number in source, start line, end line, text)
    too_short = 0
    repeats = 0

    for path in sources:
        lines = all_lines[path]
        for index, (start, end) in enumerate(chunk_lines(lines, target)):
            text = "\n".join(lines[start:end]).strip()
            if len(text.split()) < args.min_words:
                too_short += 1
                continue
            h = normalized_hash(text)
            if h in seen:
                repeats += 1
                continue
            seen.add(h)
            unique_chunks.append((path, index, start, end, text))

    print(f"Chunks: {len(unique_chunks) + too_short + repeats:,} cut, "
          f"{too_short:,} too short, {repeats:,} exact repeats, "
          f"{len(unique_chunks):,} unique.")

    if len(unique_chunks) < args.count:
        print(f"Error: only {len(unique_chunks):,} unique chunks, but --count is "
              f"{args.count:,}. Use a smaller --lines value.", file=sys.stderr)
        return 1

    # ---- Pick --count chunks, spread across all sources ----
    rng = random.Random(args.seed)
    picked = rng.sample(unique_chunks, args.count)
    # Keep them in source order so neighbouring chunk numbers are readable.
    order = {id(c): i for i, c in enumerate(unique_chunks)}
    picked.sort(key=lambda c: order[id(c)])

    # ---- Write ----
    os.makedirs(args.output_dir, exist_ok=True)
    manifest_path = os.path.join(args.output_dir, "manifest.csv")
    total_words = 0
    with open(manifest_path, "w", newline="", encoding="utf-8") as mf:
        writer = csv.writer(mf)
        writer.writerow(["file", "source", "chunk", "start_line", "end_line", "lines", "words"])
        for path, index, start, end, text in picked:
            base = os.path.splitext(os.path.basename(path))[0]
            name = f"{base}_chunk_{index:05d}.txt"
            with open(os.path.join(args.output_dir, name), "w", encoding="utf-8") as f:
                f.write(text + "\n")
            words = len(text.split())
            total_words += words
            # start_line/end_line are 1-based, inclusive, as an editor shows them.
            writer.writerow([name, os.path.basename(path), index, start + 1, end,
                             text.count("\n") + 1, words])

    print(f"Wrote {args.count:,} chunk(s) to '{args.output_dir}' "
          f"(average {total_words // args.count} words each).")
    print(f"Manifest: {manifest_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())