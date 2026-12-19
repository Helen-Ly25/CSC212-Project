"""Turns the CSV files from `benchmark` into PNG plots.

    python3 scripts/make_plots.py results        (needs: pip install matplotlib)
"""
import csv
import sys
from pathlib import Path

THRESHOLD = 10   # threshold shown in plot 10

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

folder = Path(sys.argv[1] if len(sys.argv) > 1 else "results")
BLUE, ORANGE, AQUA, YELLOW = "#257de0", "#f47230", "#00b894", "#f2a600"
INK, MUTED = "#191919", "#666666"
plt.rcParams.update({"font.size": 12, "text.color": INK, "axes.labelcolor": MUTED,
                     "xtick.color": MUTED, "ytick.color": MUTED, "axes.edgecolor": "#cccccc",
                     "axes.spines.top": False, "axes.spines.right": False, "axes.grid": True,
                     "grid.color": "#ececec", "axes.axisbelow": True, "axes.titlelocation": "left"})


def load(name):
    with open(folder / name) as f:
        rows = list(csv.DictReader(f))
    if not rows:
        print(f"{name} has no data rows, so its plot is skipped. Did the benchmark finish?")
    return rows


def plot(make):
    """Runs one plot; a CSV with no data skips that plot instead of stopping the script."""
    try:
        make()
    except (ValueError, KeyError) as e:
        plt.close("all")
        print(f"Skipped {make.__name__}: {e}")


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
def plot_1():
    rows = load("exact.csv")
    fig, ax = plt.subplots(figsize=(8, 5))
    for method, color, label in [("brute_force", ORANGE, "Brute force, every pair"),
                                 ("two_pointer", AQUA, "Sort by size + two pointers"),
                                 ("hash_maps", BLUE, "Hash maps (ours)")]:
        line(ax, pick(rows, method=method), "files", "ms", color, label)
    ax.set_xscale("log")
    ax.set_yscale("log")
    save(fig, ax, "Finding exact duplicates", "Files (log scale)", "Milliseconds (log scale)", "1_exact_time.png")


plot(plot_1)

# 2. BK-tree vs linear scan on the largest dataset
def plot_2():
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


plot(plot_2)

# 3. Precision and recall on the largest dataset
def plot_3():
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


plot(plot_3)

# 4. Grouping memory
def plot_4():
    rows = load("grouping.csv")
    fig, ax = plt.subplots(figsize=(8, 5))
    for method, color, label in [("graph_bfs", ORANGE, "Store every pair + BFS"), ("union_find", BLUE, "Union-find (ours)")]:
        scaled = [dict(r, mb=float(r["bytes"]) / 1e6) for r in pick(rows, method=method)]
        line(ax, scaled, "group_size", "mb", color, label)
    ax.set_xscale("log", base=2)
    ax.xaxis.set_major_formatter(matplotlib.ticker.FormatStrFormatter("%d"))
    ax.set_ylim(bottom=0)
    save(fig, ax, "Memory for grouping 20,000 files", "Files per group (log scale)", "Megabytes", "5_grouping_memory.png")


plot(plot_4)

# 5. Hash map vs std::map
def plot_5():
    rows = load("lookup.csv")
    fig, ax = plt.subplots(figsize=(8, 5))
    for method, color, label in [("std_map", ORANGE, "std::map (search tree)"), ("hash_map", BLUE, "Hash map (ours)")]:
        line(ax, pick(rows, method=method), "keys", "find_ns", color, label)
    ax.set_xscale("log")
    ax.set_ylim(bottom=0)
    save(fig, ax, "Time for one lookup", "Keys stored (log scale)", "Nanoseconds", "6_lookup_time.png")


plot(plot_5)

# 6. Remembering which files were seen
def plot_6():
    rows = load("seen_before.csv")
    fig, ax = plt.subplots(figsize=(8, 5))
    for method, color, label in [("hash_set", ORANGE, "Hash set of full keys"), ("cuckoo_filter", BLUE, "Cuckoo filter (ours)"),
                                 ("bloom_filter", AQUA, "Bloom filter")]:
        line(ax, pick(rows, method=method), "keys", "bits_per_key", color, label)
    ax.set_xscale("log")
    ax.set_ylim(bottom=0)
    save(fig, ax, "Memory to remember one file", "Files remembered (log scale)", "Bits per file", "7_seen_before_memory.png")


plot(plot_6)


# 8. Whole program across every set, split by stage
def plot_8():
    rows = pick(load("whole.csv"), method="ours")
    sizes = sorted({int(r["files"]) for r in rows})
    stages = [("scan", "Scan folder", "#9c9c9c"), ("exact", "Exact duplicates (hash maps)", BLUE),
              ("fingerprint", "Fingerprints (SimHash)", AQUA), ("group", "Near search (BK-tree + union-find)", ORANGE)]
    ms = {(int(r["files"]), r["stage"]): float(r["ms"]) for r in rows}
    fig, ax = plt.subplots(figsize=(8, 5))
    x = range(len(sizes))
    bottom = [0.0] * len(sizes)
    for stage, label, color in stages:
        secs = [ms.get((n, stage), 0) / 1000 for n in sizes]
        ax.bar(x, secs, bottom=bottom, width=0.6, color=color, label=label, edgecolor="white", linewidth=2)
        bottom = [b + v for b, v in zip(bottom, secs)]
    for i, total in enumerate(bottom):
        ax.annotate(f"{total:.1f} s" if total >= 1 else f"{total * 1000:.0f} ms", (i, total),
                    xytext=(0, 4), textcoords="offset points", ha="center", fontsize=11, color=INK)
    ax.set_xticks(list(x))
    ax.set_xticklabels([f"{n:,}" for n in sizes])
    ax.grid(axis="x", visible=False)
    ax.set_ylim(0, max(bottom) * 1.12)
    save(fig, ax, "Whole program time on every set", "Files", "Seconds", "8_whole_program.png", legend="upper left")


plot(plot_8)

# 9. BK-tree vs linear scan across every set, at a small and a large threshold
def plot_9():
    rows = load("near_search.csv")
    fig, axes = plt.subplots(1, 2, figsize=(11, 5), sharey=True)
    for ax, t in zip(axes, ["2", "10"]):
        for method, color, label in [("bk_tree", BLUE, "BK-tree (ours)"), ("linear_scan", ORANGE, "Linear scan")]:
            pts = sorted(pick(rows, t=t, method=method), key=lambda r: int(r["fingerprints"]))
            line(ax, pts, "fingerprints", "us_per_query", color, label)
        ax.set_xscale("log")
        ax.set_yscale("log")
        ax.set_title(f"t = {t} bits", fontsize=13, pad=10)
        ax.set_xlabel("Fingerprints (log scale)")
        ax.legend(frameon=False)
    axes[0].set_ylabel("Microseconds per query (log scale)")
    fig.suptitle("Near-duplicate search time as the data grows", x=0.02, ha="left", fontsize=14)
    fig.tight_layout()
    fig.savefig(folder / "9_near_time_by_size.png", dpi=160)
    plt.close(fig)


plot(plot_9)

# 10. Accuracy at one threshold across every set
def plot_10():
    rows = sorted(pick(load("quality.csv"), method="simhash", threshold=str(THRESHOLD)),
                  key=lambda r: int(r["files"]))
    if not rows:
        raise ValueError(f"no quality rows for threshold {THRESHOLD}")
    fig, ax = plt.subplots(figsize=(8, 5))
    line(ax, rows, "files", "precision", BLUE, "Precision")
    line(ax, rows, "files", "recall", ORANGE, "Recall")
    ax.set_xscale("log")
    ax.set_xticks([int(r["files"]) for r in rows])
    ax.set_xticklabels([f"{int(r['files']):,}" for r in rows])
    ax.minorticks_off()
    ax.set_ylim(0, 1.05)
    save(fig, ax, f"Near-duplicate accuracy on every set, t = {THRESHOLD}", "Files (log scale)",
         "Share of near-duplicate pairs", "10_quality_by_size.png", legend="lower right")


plot(plot_10)

print("Plots are in", folder)