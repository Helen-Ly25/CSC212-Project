"""Turns the CSV files from `benchmark` into PNG plots.

    python3 scripts/make_plots.py results        (needs: pip install matplotlib)
"""
import csv
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

folder = Path(sys.argv[1] if len(sys.argv) > 1 else "results")
BLUE, ORANGE, AQUA = "#257de0", "#f47230", "#00b894"
INK, MUTED = "#191919", "#666666"
plt.rcParams.update({"font.size": 12, "text.color": INK, "axes.labelcolor": MUTED,
                     "xtick.color": MUTED, "ytick.color": MUTED, "axes.edgecolor": "#cccccc",
                     "axes.spines.top": False, "axes.spines.right": False, "axes.grid": True,
                     "grid.color": "#ececec", "axes.axisbelow": True, "axes.titlelocation": "left"})


def load(name):
    with open(folder / name) as f:
        return list(csv.DictReader(f))


def line(ax, rows, x, y, color, label):
    xs, ys = [float(r[x]) for r in rows], [float(r[y]) for r in rows]
    ax.plot(xs, ys, color=color, lw=2, marker="o", ms=7, mec="white", mew=1.5, label=label)


def save(fig, ax, title, xlabel, ylabel, name, legend="best"):
    ax.set_title(title, fontsize=14, pad=14)
    ax.set_xlabel(xlabel)
    ax.set_ylabel(ylabel)
    ax.legend(frameon=False, loc=legend)
    fig.tight_layout()
    fig.savefig(folder / name, dpi=160)
    plt.close(fig)


def pick(rows, **want):
    return [r for r in rows if all(r[k] == v for k, v in want.items())]


# 1. Exact duplicates
rows = load("exact.csv")
fig, ax = plt.subplots(figsize=(8, 5))
for method, color, label in [("brute_force", ORANGE, "Brute force, every pair"),
                             ("two_pointer", AQUA, "Sort by size + two pointers"),
                             ("hash_maps", BLUE, "Hash maps (ours)")]:
    line(ax, pick(rows, method=method), "files", "ms", color, label)
ax.set_xscale("log")
ax.set_yscale("log")
save(fig, ax, "Finding exact duplicates", "Files (log scale)", "Milliseconds (log scale)", "1_exact_time.png")

# 2. BK-tree vs linear scan on the largest dataset
rows = load("near_search.csv")
largest = max(rows, key=lambda r: int(r["fingerprints"]))["fingerprints"]
for column, ylabel, title, name in [
        ("distances_per_query", "Hamming distances per query", "Work done per query", "2_near_work.png"),
        ("us_per_query", "Microseconds per query", "Time per query", "3_near_time.png")]:
    fig, ax = plt.subplots(figsize=(8, 5))
    for method, color, label in [("bk_tree", BLUE, "BK-tree (ours)"), ("linear_scan", ORANGE, "Linear scan")]:
        line(ax, pick(rows, fingerprints=largest, method=method), "t", column, color, label)
    ax.set_ylim(bottom=0)
    save(fig, ax, f"{title}, {int(largest):,} fingerprints", "Threshold t (bits)", ylabel, name)

# 3. Precision and recall on the largest dataset
rows = load("quality.csv")
largest = max(rows, key=lambda r: int(r["files"]))["files"]
fig, ax = plt.subplots(figsize=(8, 5))
found = pick(rows, files=largest, method="simhash")
line(ax, found, "threshold", "precision", BLUE, "Precision")
line(ax, found, "threshold", "recall", ORANGE, "Recall")
ax.set_ylim(0, 1.05)
ax.set_xticks(range(0, 21, 2))
save(fig, ax, f"Near-duplicate quality, {int(largest):,} files", "Threshold t (bits)",
     "Share of near-duplicate pairs", "4_quality.png", legend="center right")

# 4. Grouping memory
rows = load("grouping.csv")
fig, ax = plt.subplots(figsize=(8, 5))
for method, color, label in [("graph_bfs", ORANGE, "Store every pair + BFS"), ("union_find", BLUE, "Union-find (ours)")]:
    scaled = [dict(r, mb=float(r["bytes"]) / 1e6) for r in pick(rows, method=method)]
    line(ax, scaled, "group_size", "mb", color, label)
ax.set_xscale("log", base=2)
ax.xaxis.set_major_formatter(matplotlib.ticker.FormatStrFormatter("%d"))
ax.set_ylim(bottom=0)
save(fig, ax, "Memory for grouping 20,000 files", "Files per group (log scale)", "Megabytes", "5_grouping_memory.png")

# 5. Hash map vs std::map
rows = load("lookup.csv")
fig, ax = plt.subplots(figsize=(8, 5))
for method, color, label in [("std_map", ORANGE, "std::map (search tree)"), ("hash_map", BLUE, "Hash map (ours)")]:
    line(ax, pick(rows, method=method), "keys", "find_ns", color, label)
ax.set_xscale("log")
ax.set_ylim(bottom=0)
save(fig, ax, "Time for one lookup", "Keys stored (log scale)", "Nanoseconds", "6_lookup_time.png")

# 6. Remembering which files were seen
rows = load("seen_before.csv")
fig, ax = plt.subplots(figsize=(8, 5))
for method, color, label in [("hash_set", ORANGE, "Hash set of full keys"), ("cuckoo_filter", BLUE, "Cuckoo filter (ours)"),
                             ("bloom_filter", AQUA, "Bloom filter")]:
    line(ax, pick(rows, method=method), "keys", "bits_per_key", color, label)
ax.set_xscale("log")
ax.set_ylim(bottom=0)
save(fig, ax, "Memory to remember one file", "Files remembered (log scale)", "Bits per file", "7_seen_before_memory.png")
print("Plots are in", folder)
