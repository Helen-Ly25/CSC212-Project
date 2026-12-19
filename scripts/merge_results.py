"""Combines benchmark results from separate runs into one folder.

Run the benchmark once per dataset, each into its own folder, then:

    python scripts/merge_results.py results results_A results_B results_C results_D

The first folder is created (or overwritten) with every row from the others.
The tests that do not use a dataset (lookup, grouping, seen_before) are the same
in every run, so those are taken from the first run only.
"""
import csv
import sys
from pathlib import Path

PER_DATASET = ["exact.csv", "near_search.csv", "quality.csv", "whole.csv"]
SAME_EVERY_RUN = ["lookup.csv", "grouping.csv", "seen_before.csv"]


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    out = Path(sys.argv[1])
    runs = [Path(p) for p in sys.argv[2:]]
    for run in runs:
        # exact.csv gets its rows last, so a run that stopped early has none.
        exact = run / "exact.csv"
        if not exact.is_file() or len(exact.read_text().splitlines()) < 2:
            print(f"{run} is incomplete: run the benchmark for it again.")
            return 1
    out.mkdir(parents=True, exist_ok=True)

    for name in PER_DATASET + SAME_EVERY_RUN:
        sources = runs if name in PER_DATASET else runs[:1]
        header, rows = None, []
        for run in sources:
            with open(run / name, newline="") as f:
                reader = csv.reader(f)
                header = next(reader)
                rows.extend(reader)
        with open(out / name, "w", newline="") as f:
            writer = csv.writer(f)
            writer.writerow(header)
            writer.writerows(rows)
        print(f"{name}: {len(rows)} rows")
    print(f"Combined results are in {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
