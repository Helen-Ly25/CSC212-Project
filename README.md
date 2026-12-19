# Duplicate and near-duplicate finder (CSC 212)

Finds groups of identical and similar `.txt` files in a folder. Runs entirely on your computer.

## What you need

- A C++17 compiler: `g++` (MinGW on Windows, or GCC/Clang on Mac and Linux). CMake is optional.
- Python 3 with matplotlib, only for splitting the source texts and making the plots.

Commands below are for PowerShell on Windows. On Mac or Linux, use `/` instead of `\`, drop `.exe`, and use
`python3` instead of `python`.

## Build

From this folder:

```
mkdir build
g++ -std=c++17 -O2 -Iinclude -Iinclude/dupfinder src/*.cpp tests/run_tests.cpp -o build/run_tests
g++ -std=c++17 -O2 -Iinclude -Iinclude/dupfinder src/*.cpp apps/make_dataset.cpp -o build/make_dataset
g++ -std=c++17 -O2 -Iinclude -Iinclude/dupfinder src/*.cpp apps/main.cpp -o build/dupfinder
g++ -std=c++17 -O2 -Iinclude -Iinclude/dupfinder src/*.cpp apps/benchmark.cpp -o build/benchmark
.\build\run_tests.exe
```

The last command should end with `All checks passed.` With CMake installed, `cmake -S . -B build` and
`cmake --build build` build all four instead.

| Program | What it does |
|---|---|
| `run_tests` | Checks each structure against a simpler one, and the whole program on a small folder |
| `make_dataset` | Builds a folder of `.txt` files with known duplicates, plus an answer key |
| `dupfinder` | The finder itself: prints the duplicate and near-duplicate groups in a folder |
| `benchmark` | Compares each structure with its baseline and writes the results as CSV files |

## Run the finder

```
.\build\dupfinder.exe <folder> [--t BITS] [--cache FILE] [--show N]
```

| Option | Meaning | Default |
|---|---|---|
| `--t BITS` | Near-duplicate threshold: how many of the 64 fingerprint bits may differ (0 to 64) | 8 |
| `--cache FILE` | Keep fingerprints in FILE, so the next run can skip unchanged files | off |
| `--show N` | Print at most N groups of each kind; 0 prints all | 10 |

It prints the exact groups, the near-duplicate groups, the time for each stage and, with `--cache`, what the
cuckoo filter did.

## How it fits together

`src/pipeline.cpp` runs every stage in order. No data structure calls another one directly, except where a small
connecting file does it. A file's ID is its position in the scanner's sorted list, and every stage uses that ID.

| Step | Code | Passes on |
|---|---|---|
| 1. Scan the folder | `file_scanner` | list of files, with IDs |
| 2. Find exact copies | `duplicate_finder` (two `hash_map`s) | groups of identical files |
| 3. Skip files seen last time (with `--cache`) | `cuckoo_filter`, `fingerprint_cache` | saved similarity hashes |
| 4. Fingerprint the other files, one per exact group | `simhash` | a 64-bit similarity hash |
| 5. Find similar fingerprints | `bk_tree` | pairs within `t` bits |
| 6. Merge pairs into groups | `near_dup_grouping`, `union_find` | final groups |

### What counts as a near-duplicate

Two files that are not identical and whose similarity hashes differ by at most `t` of 64 bits. The hash is built
from every pair of neighbouring words, ignoring case and punctuation, so changing a few words changes only a few
bits. Files are also grouped through a chain: if A matches B and B matches C, all three are one group.

### The cuckoo filter

With `--cache FILE`, similarity hashes are saved between runs. The key is made from a file's path, size and
modified time. The saved hashes stay on disk; the filter is in memory and is checked first:

- **Definitely not seen:** read the file and compute its hash, without searching the saved hashes.
- **Probably seen:** look the key up in the saved hashes. This also catches the filter's false positives.

The filter is rebuilt from the cache file at the start of each run. Deleted and changed files are left out when
the cache is saved, so their old entries disappear without calling `erase`. The exact-duplicate step does not use
the cache.

## Make the datasets

**1. Split the source texts.** `scripts/split_txt.py` cuts the 43 EnronSent files into 23,537 unique chunks of
at least 20 words, dropping exact repeats. It needs nothing beyond Python.

```
python scripts\split_txt.py <folder of raw .txt files> data\enron_chunks
```

If it stops with "only N unique chunks", delete the output folder and add `--lines 20` (or lower).

**2. Make the four sets.** The same seed and chunks always give the same files.

```
.\build\make_dataset.exe datasets\txt\groupA 500  42 --originals data\enron_chunks
.\build\make_dataset.exe datasets\txt\groupB 1000 42 --originals data\enron_chunks
.\build\make_dataset.exe datasets\txt\groupC 2000 42 --originals data\enron_chunks
.\build\make_dataset.exe datasets\txt\groupD 4000 42 --originals data\enron_chunks
```

Each set has a `files` folder and `answer_key.csv`, which lists every file's group, its kind (`original`,
`exact` or `near`), and for near copies the edit made and how much. Each original is a different Enron chunk.
The copies follow the team's plan, `datasetPlans` at the top of `apps/make_dataset.cpp`:

| Set | Files | Originals | Exact copies | Originals with 2 / 3 / 4 / 5 exact copies | Near copies | Originals with 2 / 3 / 4 / 5 near copies |
|---|---|---|---|---|---|---|
| A | 500 | 450 | 36 | 8 / 2 / 1 / 2 | 14 | 1 / 1 / 1 / 1 |
| B | 1,000 | 900 | 70 | 15 / 6 / 3 / 2 | 30 | 4 / 3 / 2 / 1 |
| C | 2,000 | 1,820 | 120 | 20 / 15 / 5 / 3 | 60 | 8 / 6 / 4 / 2 |
| D | 4,000 | 3,600 | 280 | 75 / 20 / 10 / 6 | 120 | 16 / 12 / 8 / 4 |

A near copy has 1, 2, 5 or 10% of its words changed, or of its lines swapped, added or deleted. Set C's split
adds up to 180 copies, so it has 1,820 originals. Any other file count uses 8% exact and 2% near copies.

## Run the evaluation

**1. Run the benchmark.** It took 1 minute 39 seconds on a 2-core Linux machine; expect longer on Windows.

```
.\build\benchmark.exe results datasets\txt\groupA datasets\txt\groupB datasets\txt\groupC datasets\txt\groupD --brute-max 4000
```

| Option | Meaning | Default |
|---|---|---|
| `--runs N` | Average each time over N runs. 2 saves time; 5 gives steadier numbers | 5 |
| `--brute-max N` | Skip brute force on datasets larger than N | 2500 |
| `--jaccard-max N` | Skip the all-pairs word comparison on datasets larger than N | 10000 |

Each folder listed after `results` must contain `files` and `answer_key.csv`. Brute force on more than 1,000
files always runs once. The run is finished when it prints `CSV files are in results`; the CSV files exist from
the start but fill in as it goes.

If a method finds different exact groups from the hash maps, the run stops with `CHECK FAILED` and names the
files that differ. A finished run therefore also shows that every method agreed.

**2. Or run each set separately** and combine the results, so a slow or failed run only needs repeating once:

```
.\build\benchmark.exe results_A datasets\txt\groupA --brute-max 4000
(the same for B, C and D)
python scripts\merge_results.py results results_A results_B results_C results_D
```

**3. Make the plots.** Once, set up Python: `py -m venv .venv`, `.venv\Scripts\Activate.ps1`, then
`python -m pip install matplotlib`. After that:

```
python scripts\make_plots.py results
```

| File | What it compares |
|---|---|
| `exact.csv`, `1_exact_time.png` | Exact duplicates: hash maps, two pointers, brute force |
| `near_search.csv`, `2_near_work.png`, `3_near_time.png` | One near-duplicate lookup: BK-tree vs linear scan, t = 0 to 16 in steps of 2 |
| `quality.csv`, `4_quality.png` | Precision, recall and F1 for every t from 0 to 20, and for the all-pairs word comparison |
| `grouping.csv`, `5_grouping_memory.png` | Grouping: union-find vs storing every pair and running BFS |
| `lookup.csv`, `6_lookup_time.png` | One lookup: hash map vs `std::map` |
| `seen_before.csv`, `7_seen_before_memory.png` | Remembering files: cuckoo filter, Bloom filter, hash set |
| `whole.csv` | Time for each stage of the finder |

To include t = 5 in the BK-tree comparison, change `t += 2` to `++t` in `nearSearch` in `apps/benchmark.cpp`
and rebuild the benchmark. The quality results already include every t.

## Results

On **generated text** (not Enron), on a 2-core Linux machine, means of 5 runs. Brute force above 1,000 files and
the all-pairs word comparison ran once. Rerun on the Enron sets for the report.

| Part | Ours | Baseline | Result |
|---|---|---|---|
| Exact, 4,000 files | hash maps: 17 ms | every pair, byte by byte: 25.4 s | about 1,500x faster |
| Exact, 4,000 files | hash maps: 17 ms | sort by size + two pointers: 11 ms | **1.6x slower** at every size tested |
| Exact, growth from 500 to 4,000 files | hash maps: time grows as about n^1.3 | brute force: n^2.0 | brute force makes exactly n(n-1)/2 = 7,998,000 comparisons at 4,000 |
| One lookup, 1,000,000 keys | hash map: 29 ns | `std::map`: 984 ns | 34x faster |
| Grouping memory, groups of 512 | union-find: 0.32 MB | store pairs + BFS: 41 MB | 129x less |
| Seen before, 5,000 files | cuckoo filter: 26 bits per file | hash set of full keys: 193 bits | 7x less |
| Seen before, 5,000 files | cuckoo filter: 26 bits per file | Bloom filter: 13 bits | **2x more**, but it can delete and is 4x faster |
| Near search, 3,720 fingerprints, t = 0 | BK-tree: 0.07 us per query | linear scan: 11 us | 160x faster |
| Near search, 3,720 fingerprints, t = 8 | BK-tree: 67 us per query | linear scan: 12 us | **6x slower** |
| Near quality, 4,000 files, t = 8 | precision 100%, recall 83% | | |
| Near quality, 4,000 files, t = 5 | precision 100%, recall 59% | | |

**Exact duplicates.** The hash maps only read files whose size is shared with another file, then compare hashes.
Two pointers sorts by size and compares bytes inside each run of equal sizes. Up to 4,000 files the sorting is
cheap, so two pointers wins; in earlier tests the hash maps only overtook it above about 10,000 files.

**Seen before.** The cuckoo filter's measured false-positive rate was 0.09% to 0.15%, below its limit of 0.20%
(the limit assumes a full table). It uses more memory than the Bloom filter because each 12-bit fingerprint is
stored in 16 bits, and the table size is always a power of two, so it can be half empty.

**Near search.** The BK-tree wins only for very small t. It can only skip branches outside `d - t` to `d + t`, and
unrelated 64-bit fingerprints are nearly all about 32 bits apart, so at t = 8 a query still visits 57% of the tree.
Each visit also jumps to a separate node of about 300 bytes, while the linear scan reads 8-byte numbers in a row.

**Threshold.** Every near pair reported was correct at both t = 5 and t = 8, so the larger t finds more without
adding mistakes. Enron text may differ: on real emails, check `4_quality.png` before choosing t.

## Known limits

- If a folder cannot be read partway through a scan, the scanner stops early without reporting an error.
- Very short texts have few words, so one edit can change many fingerprint bits and the match is missed.
- Only `.txt` files are compared.
- Precision on Enron may look lower than it is: emails share quoted replies and signatures, so some reported pairs
  may be real near-duplicates that the answer key does not know about.