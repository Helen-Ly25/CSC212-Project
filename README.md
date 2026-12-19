# Duplicate and near-duplicate finder (CSC 212)

## What it does

`dupfinder` scans a folder of `.txt` files and reports two kinds of groups:

- **Exact duplicates**: files whose contents are identical, byte for byte.
- **Near-duplicates**: files that are not identical but say almost the same thing, for example a copy with a few
  words changed or a few lines added, deleted or swapped.

It runs entirely on your computer, from the terminal. Each stage uses a data structure built for this project:

| Stage | Data structure |
|---|---|
| Find exact copies | hash maps (by size, then by content hash) |
| Fingerprint each file | SimHash (a 64-bit similarity hash) |
| Find similar fingerprints | BK-tree |
| Merge similar pairs into groups | union-find |
| Skip unchanged files on the next run (optional) | cuckoo filter + fingerprint cache |

The repository also contains tools to build test sets with known answers, and a benchmark that compares each data
structure with a simpler baseline.

## Requirements

- A C++17 compiler: `g++` (MinGW/MSYS2 on Windows, or GCC/Clang on Mac and Linux).
- Python 3 with matplotlib, only for making datasets and plots. You do not need it to build or run the finder.

Commands below are for PowerShell on Windows. On Mac or Linux, use `/` instead of `\`, drop `.exe`, and use
`python3` instead of `python`.

## Build

From the repository folder:

```
mkdir build
g++ -std=c++17 -O2 -Iinclude -Iinclude/dupfinder src/*.cpp apps/main.cpp -o build/dupfinder
g++ -std=c++17 -O2 -Iinclude -Iinclude/dupfinder src/*.cpp tests/run_tests.cpp -o build/run_tests
.\build\run_tests.exe
```

The last command should end with `All checks passed.`

To build the other tools as well (they are only needed for the datasets and the benchmark):

```
g++ -std=c++17 -O2 -Iinclude -Iinclude/dupfinder src/*.cpp apps/make_dataset.cpp -o build/make_dataset
g++ -std=c++17 -O2 -Iinclude -Iinclude/dupfinder src/*.cpp apps/find_similar_chunks.cpp -o build/find_similar_chunks
g++ -std=c++17 -O2 -Iinclude -Iinclude/dupfinder src/*.cpp apps/check_dataset.cpp -o build/check_dataset
g++ -std=c++17 -O2 -Iinclude -Iinclude/dupfinder src/*.cpp apps/benchmark.cpp -o build/benchmark
g++ -std=c++17 -O2 -Iinclude -Iinclude/dupfinder src/*.cpp apps/brute_only.cpp -o build/brute_only
```

| Program | What it does |
|---|---|
| `dupfinder` | The finder: prints the exact and near-duplicate groups in a folder |
| `run_tests` | Checks each structure against a simpler one, and the whole program on a small folder |
| `make_dataset` | Builds a test set of `.txt` files with planted copies, plus an answer key |
| `find_similar_chunks` | Removes source chunks that are already similar to each other, before sets are built |
| `check_dataset` | Runs the finder on a test set and explains every difference from its answer key |
| `benchmark` | Compares each structure with its baseline and writes the results as CSV files |
| `brute_only` | Runs only the brute-force baseline on one test set |

## Run

```
.\build\dupfinder.exe <folder> [--t BITS] [--cache FILE] [--show N]
```

| Option | Meaning | Default |
|---|---|---|
| `--t BITS` | Near-duplicate threshold: how many of the 64 fingerprint bits may differ (0 to 64). Higher finds more, looser matches | 5 |
| `--cache FILE` | Keep fingerprints in FILE, so the next run can skip files that have not changed | off |
| `--show N` | Print at most N groups of each kind; 0 prints all | 10 |

Running it with no folder prints this usage message.

## Example

Set A (500 files) is included in the repository. Find its duplicates, showing one group of each kind:

```
.\build\dupfinder.exe datasets\txt\groupA\files --show 1
```

Output:

```
Scanned 500 .txt files in datasets\txt\groupA\files

EXACT DUPLICATES: 13 groups
  Group 1 (5 files)
    file_000000.txt  (3576 bytes)
    file_000236.txt  (3576 bytes)
    file_000295.txt  (3576 bytes)
    file_000374.txt  (3576 bytes)
    file_000481.txt  (3576 bytes)
  ... 12 more (use --show 0 to see all)

NEAR-DUPLICATES (within 5 bits): 4 groups
  Group 1 (5 files)
    file_000049.txt  (2301 bytes)
    file_000173.txt  (2177 bytes)
    file_000299.txt  (2164 bytes)
    file_000321.txt  (2169 bytes)
    file_000422.txt  (2169 bytes)
  ... 3 more (use --show 0 to see all)

TIME
  scan folder                   56.9 ms
  exact (hash maps)           1451.8 ms   120 files hashed
  similarity hash             6456.2 ms   464 files read, 0 reused from cache
  near (BK-tree + union)         2.0 ms   25 similar pairs
  total                       7966.9 ms
```

The near-duplicate files in a group differ slightly in size because each one is an edited copy. Times depend on
your machine.

Some variations:

```
.\build\dupfinder.exe datasets\txt\groupA\files --t 10 --show 0     # looser matching, print every group
.\build\dupfinder.exe datasets\txt\groupA\files --cache fp.cache    # run twice: the second run reuses fingerprints
.\build\check_dataset.exe datasets\txt\groupA --t 10                # compare the result with the answer key
```

## Repository layout

| Folder | Contents |
|---|---|
| `apps/` | The programs: the finder, dataset tools and the benchmark |
| `include/dupfinder/`, `src/` | The data structures and the pipeline that connects them |
| `tests/` | `run_tests.cpp`: checks each structure against a simpler one |
| `scripts/` | Python scripts: merge benchmark runs and make plots |
| `datasets/` | `split_txt.py`, and the test sets made by `make_dataset` (`datasets/txt/groupA` to `groupF`) |
| `results/` | Benchmark output: CSV files and plots |

Generated files are not stored in Git (see `.gitignore`): `build/`, the virtual environment, the raw Enron text and
the benchmark's CSV files.

## How it fits together

`src/pipeline.cpp` runs every stage in order. No data structure calls another one directly, except where a small
connecting file does it. A file's ID is its position in the scanner's sorted list, and every stage uses that ID.

| Step | Code | Passes on |
|---|---|---|
| 1. Scan the folder | `file_scanner` | list of files, with IDs |
| 2. Find exact copies | `duplicate_finder` (two `hash_map`s: size, then content hash) | groups of identical files |
| 3. Skip files seen last time (with `--cache`) | `cuckoo_filter`, `fingerprint_cache` | saved similarity hashes |
| 4. Fingerprint the other files, one per exact group | `simhash` | a 64-bit similarity hash |
| 5. Find similar fingerprints | `bk_tree` | pairs within `t` bits |
| 6. Merge pairs into groups | `near_dup_grouping`, `union_find` | final groups |

**Near-duplicates.** Two files that are not identical and whose similarity hashes differ by at most `t` of 64 bits.
The hash is built from every pair of neighbouring words, ignoring case and punctuation, so changing a few words
changes only a few bits. Files are also grouped through a chain: if A matches B and B matches C, all three are one
group.

**The cuckoo filter.** With `--cache FILE`, similarity hashes are saved between runs, keyed by each file's path,
size and modified time. The filter is checked first: a file it has definitely not seen is read and fingerprinted;
for a file it has probably seen, the saved hash is looked up in the cache file, which also catches the filter's
false positives. Deleted and changed files are left out when the cache is saved, so their entries disappear
without calling `erase`.

## Make the datasets

**1. Split the source texts.** `split_txt.py` cuts the 43 EnronSent files into 23,537 chunks of at least 20 words,
dropping exact repeats (ignoring case and spacing).

```
python datasets\split_txt.py <raw Enron folder> <chunks folder>
```

**2. Remove chunks that are already similar.** Emails repeat quoted replies, signatures and disclaimers, so
different chunks can be near-duplicates of each other, which would count as wrong matches. This compares every pair
of chunks with the finder's own SimHash and keeps a chunk only if it is more than 12 bits from every chunk already
kept. It kept 21,186 of 23,537.

```
.\build\find_similar_chunks.exe <chunks folder> similar_chunks.csv --clean <cleaned chunks folder>
```

**3. Make the six sets.** The same seed and chunks always give the same files.

```
.\build\make_dataset.exe datasets\txt\groupA 500 42 --originals <cleaned chunks folder>
.\build\make_dataset.exe datasets\txt\groupB 1000 42 --originals <cleaned chunks folder>
.\build\make_dataset.exe datasets\txt\groupC 2000 42 --originals <cleaned chunks folder>
.\build\make_dataset.exe datasets\txt\groupD 4000 42 --originals <cleaned chunks folder>
.\build\make_dataset.exe datasets\txt\groupE 8000 42 --originals <cleaned chunks folder>
.\build\make_dataset.exe datasets\txt\groupF 16000 42 --originals <cleaned chunks folder>
```

Each set has a `files` folder and `answer_key.csv`, which lists every file's group, its kind (`original`, `exact`
or `near`) and, for near copies, the edit made. Each original is a different chunk. Copy counts do not include the
originals they were made from. The split is `datasetPlans` at the top of `apps/make_dataset.cpp`:

| Set | Files | Originals | Exact copies | Originals with 2 / 3 / 4 / 5 exact copies | Near copies | Originals with 2 / 3 / 4 / 5 near copies |
|---|---|---|---|---|---|---|
| A | 500 | 450 | 36 | 8 / 2 / 1 / 2 | 14 | 1 / 1 / 1 / 1 |
| B | 1,000 | 900 | 70 | 15 / 6 / 3 / 2 | 30 | 4 / 3 / 2 / 1 |
| C | 2,000 | 1,820 | 120 | 20 / 15 / 5 / 3 | 60 | 8 / 6 / 4 / 2 |
| D | 4,000 | 3,600 | 280 | 75 / 20 / 10 / 6 | 120 | 16 / 12 / 8 / 4 |
| E | 8,000 | 7,200 | 560 | 150 / 40 / 20 / 12 | 240 | 32 / 24 / 16 / 8 |
| F | 16,000 | 14,400 | 1,120 | 300 / 80 / 40 / 24 | 480 | 64 / 48 / 32 / 16 |

A near copy has 1, 2, 5 or 10% of its words changed, or of its lines swapped, added or deleted. Testing stops at
16,000 files: a 25,000-file set would need 22,500 cleaned chunks.

**4. Check a set against its answer key:** `.\build\check_dataset.exe datasets\txt\groupA --t 10`

## Run the evaluation

**1. Run the benchmark,** one run for sets A to C and one for each larger set, so a slow run only has to be
repeated for that set. Brute force and the all-pairs word comparison grow as n², so they run only up to 2,000 files.

```
.\build\benchmark.exe results_ABC datasets\txt\groupA datasets\txt\groupB datasets\txt\groupC --runs 2 --brute-max 2000 --jaccard-max 2000
.\build\benchmark.exe results_D datasets\txt\groupD --runs 2 --brute-max 2000 --jaccard-max 2000
.\build\benchmark.exe results_E datasets\txt\groupE --runs 2 --brute-max 2000 --jaccard-max 2000
.\build\benchmark.exe results_F datasets\txt\groupF --runs 2 --brute-max 2000 --jaccard-max 2000
python scripts\merge_results.py results results_ABC results_D results_E results_F
```

| Option | Meaning | Default |
|---|---|---|
| `--runs N` | Average each time over N runs | 5 |
| `--brute-max N` | Skip brute force on sets larger than N | 2500 |
| `--jaccard-max N` | Skip the all-pairs word comparison on sets larger than N | 10000 |

A run is finished when it prints `CSV files are in ...`. If two methods find different exact groups, it stops with
`CHECK FAILED` and names the files, so a finished run also shows that every method agreed. To add one brute-force
point on a larger set: `.\build\brute_only.exe datasets\txt\groupD results_D`

**2. Make the plots.** Once, set up Python: `py -m venv .venv`, `.venv\Scripts\Activate.ps1`, then
`python -m pip install matplotlib`. After that: `python scripts\make_plots.py results`

| File | What it compares |
|---|---|
| `exact.csv`, `1_exact_time.png` | Exact duplicates: hash maps, two pointers, brute force, on every set |
| `near_search.csv`, `2_near_work.png`, `3_near_time.png` | One near-duplicate lookup: BK-tree vs linear scan, for every t from 0 to 16 |
| `quality.csv`, `4_quality.png` | Precision, recall and F1 for every t from 0 to 20, and for the all-pairs word comparison |
| `grouping.csv`, `5_grouping_memory.png` | Grouping: union-find vs storing every pair and running BFS |
| `lookup.csv`, `6_lookup_time.png` | One lookup: hash map vs `std::map` |
| `seen_before.csv`, `7_seen_before_memory.png` | Remembering files: cuckoo filter, Bloom filter, hash set |
| `whole.csv`, `8_whole_program.png` | Time for each stage of the finder, on every set |

## Results

From the cleaned Enron sets A to F on a Windows laptop, means of 2 runs. Brute force above 1,000 files and the
all-pairs word comparison ran once.

| Part | Ours | Baseline | Result |
|---|---|---|---|
| Exact, 2,000 files | hash maps: 320 ms | every pair, byte by byte: 648 s | about 2,000× faster |
| Exact, 16,000 files | hash maps: 4.69 s | sort by size + two pointers: 12.81 s | 2.7× faster |
| Exact, growth from 4,000 to 16,000 files | hash maps: 6.5× longer | two pointers: 12.9× longer | hash maps overtake two pointers between 2,000 and 4,000 files |
| Exact, growth from 500 to 2,000 files | | brute force: 37.5 s to 648 s | about 4.2× per doubling: O(n²) |
| Whole finder, 16,000 files | 13.8 s in total | | fingerprinting 41%, exact duplicates 35%, scanning 15%, near search 9% |
| Near accuracy, 2,000 files | 1.3 s for the whole finder; precision and recall 1.00 at t = 10 | all-pairs word comparison: 10.6 s; best precision 0.99, recall 1.00 | same accuracy, about 8× faster |
| Near search, 14,719 fingerprints, t = 2 | BK-tree: 7.2 µs per query | linear scan: 91 µs | 12.6× faster |
| Near search, 14,719 fingerprints, t = 8 | BK-tree: 527 µs, 7,775 distances | linear scan: 91 µs, 14,719 distances | **5.8× slower**, despite 47% less work |
| Near search memory, 14,719 fingerprints | BK-tree: 4.4 MB (300 bytes each) | linear scan: 0.12 MB (8 bytes each) | **37× more** |
| Near accuracy, 16,000 files, t = 8 | precision 1.00, recall 0.86 | | |
| Near accuracy, 16,000 files, t = 11 | precision 0.99, recall 0.94 | | best F1 (0.97) |
| One lookup, 1,000,000 keys | hash map: 61 ns | `std::map`: 1,078 ns | 17.7× faster |
| Grouping, groups of 512 among 20,000 files | union-find: 0.32 MB, 60 ms | store pairs + BFS: 41.4 MB, 81 ms | 129× less memory |
| Seen before, 25,000 files | cuckoo filter: 21 bits per file | hash set of full keys: 236 bits | 11× less |
| Seen before, 25,000 files | cuckoo filter: 21 bits, 15 ns per lookup | Bloom filter: 13 bits, 45 ns | **1.6× more memory**, but 3× faster and can delete |

**Exact duplicates.** Up to 2,000 files, two pointers is slightly faster. With more files, more of them share a size,
and two pointers compares every equal-size file byte by byte (38,436 comparisons at 16,000 files), while the hash maps
compare 64-bit hashes.

**Near search.** The BK-tree wins only below t = 4. It can only skip branches outside `d - t` to `d + t`, and
unrelated 64-bit fingerprints are about 32 bits apart, so at t = 8 a query still visits 53% of the tree. Each visit
also jumps to a separate node of about 300 bytes, while the linear scan reads 8-byte numbers in a row.

**Threshold.** Precision is 1.00 at every threshold up to 10 on every set, and 0.98 or more through t = 12. From
t = 13 it collapses, because the cleaning step only kept unrelated chunks more than 12 bits apart. Recall rises with
t: at 16,000 files it is 0.66 at t = 5, 0.86 at t = 8 and 0.92 at t = 10. A threshold of 10 to 12 gives the best
results on this data; the default (5) is set in `include/dupfinder/pipeline.h` (`defaultThreshold`), and `--t`
overrides it.

**Seen before.** The cuckoo filter's measured false-positive rate was 0.09% to 0.15%, below its limit of 0.20%. It
uses more memory than the Bloom filter because each 12-bit fingerprint is stored in 16 bits and the table size is
always a power of two.

## Known limits

- If a folder cannot be read partway through a scan, the scanner stops early without reporting an error.
- Very short texts have few words, so one edit can change many fingerprint bits and the match is missed.
- Only `.txt` files are compared.
