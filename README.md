# CSC212-Project
Project focuses on clearing duplicate and near-duplicate `.txt` files within a provided directory of the system. Runs entirely on your computer.

## Build and run

Needs a C++17 compiler (GCC or Clang) and CMake. Plots also need Python with matplotlib.

```
cmake -S . -B build && cmake --build build
./build/run_tests
./build/make_dataset data/d2500 2500          # add --originals DIR to use your own texts
./build/dupfinder data/d2500/files            # options: --t 8  --cache data/my.cache  --show 0
```

Without CMake:

```
g++ -std=c++17 -O2 -Iinclude -Iinclude/dupfinder src/*.cpp apps/main.cpp -o dupfinder
```

## How it fits together

`src/pipeline.cpp` runs every stage in order. No data structure calls another one directly, except where a
small connecting file does it. A file's ID is its position in the scanner's sorted list, and every stage uses that ID.

| Step | Code | Passes on |
|---|---|---|
| 1. Scan the folder | `file_scanner` | list of files, with IDs |
| 2. Find exact copies | `duplicate_finder` (two `hash_map`s) | groups of identical files |
| 3. Skip files seen last time (with `--cache`) | `cuckoo_filter`, `fingerprint_cache` | saved similarity hashes |
| 4. Fingerprint the other files, one per group | `simhash` | a 64-bit similarity hash |
| 5. Find similar fingerprints | `bk_tree` | pairs within `t` bits |
| 6. Merge pairs into groups | `near_dup_grouping`, `union_find` | final groups |

### The cuckoo filter

With `--cache FILE`, similarity hashes are saved between runs. The key is made from a file's path, size and
modified time. The saved hashes stay on disk; the filter is in memory and is checked first:

- **Definitely not seen:** read the file and compute its hash, without searching the saved hashes.
- **Probably seen:** look the key up in the saved hashes. This also catches the filter's false positives.

The filter is rebuilt from the cache file at the start of each run. Deleted and changed files are left out when the
cache is saved, so their old entries disappear without calling `erase`. The exact-duplicate step does not use the cache.

## What counts as a near-duplicate

Two files that are not identical and whose similarity hashes differ by at most `t` = 5 of 64 bits. Files can
also be grouped through a chain: if A matches B and B matches C, all three are one group.

## Running the evaluation

```
for n in 500 2500 10000 25000; do ./build/make_dataset data/d$n $n; done
./build/benchmark results data/d500 data/d2500 data/d10000 data/d25000
python3 scripts/make_plots.py results
```

10% of the files in each dataset are copies: 80% of those exact, 20% near (1 to 10% of words or lines edited).
Half of the groups have 2 files, the rest 3 to 5.

## Results

On generated text, with a 2-core Linux machine. Times are means of 5 runs, except brute force at 2,500 and
10,000 files and the all-pairs word comparison, which ran once.

| Part | Ours | Baseline | Result |
|---|---|---|---|
| Exact, 10,000 files | hash maps: 0.08 s | every pair, byte by byte: 247 s | about 3,000x faster |
| Exact, 25,000 files | hash maps: 0.24 s | sort by size + two pointers: 0.46 s | 1.9x faster (slower at 10,000 files and below) |
| One lookup, 1,000,000 keys | hash map: 35 ns | `std::map`: 1,187 ns | 34x faster |
| Grouping memory, groups of 512 | union-find: 0.32 MB | store pairs + BFS: 41 MB | 129x less |
| Seen before, 25,000 files | cuckoo filter: 21 bits per file | hash set of full keys: 236 bits | 11x less |
| Seen before, 25,000 files | cuckoo filter: 21 bits per file | Bloom filter: 13 bits | **1.6x more**, but it can delete and is 5x faster |
| Near search, 23,000 files, t = 2 | BK-tree: 8 us per query | linear scan: 100 us | 13x faster |
| Near search, 23,000 files, t = 5 | BK-tree: 1,048 us per query | linear scan: 111 us | **9x slower** |
| Near quality, 25,000 files, t = 5 | precision 100%, recall 84% | | |

The cuckoo filter's measured false-positive rate was 0.09% to 0.15%, below its limit of 0.20% (the limit assumes a
full table). It uses more memory than the Bloom filter because each 12-bit fingerprint is stored in 16 bits, and the
table size is always a power of two, so it can be half empty.

The BK-tree loses at t = 8 because it can only skip branches outside `d - t` to `d + t`. Unrelated 64-bit
fingerprints are nearly all about 32 bits apart, so that range covers most of the tree: it still visits 51% of the
nodes. Each visit also jumps to a separate node of about 300 bytes, while the linear scan reads 8-byte numbers in a row.

## Known limits

- If a folder cannot be read partway through a scan, the scanner stops early without reporting an error.
- Very short texts have few words, so one edit can change many fingerprint bits and the match is missed.
- Only `.txt` files are compared.
