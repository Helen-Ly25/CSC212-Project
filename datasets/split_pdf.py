#!/usr/bin/env python3
"""
split_pdf.py

Splits every .pdf in a directory into one-page .pdf files.
Based on the pikepdf approach from:
https://thepythoncode.com/article/split-pdf-files-in-python

Naming: each page keeps the original name with its page number appended,
starting at 0 (same convention as the tutorial):
    report.pdf  ->  report-0.pdf, report-1.pdf, report-2.pdf, ...

Setup (once):
    pip install pikepdf

Usage:
    python split_pdfs.py <input_dir>
    python split_pdfs.py <input_dir> -o <output_dir>
    python split_pdfs.py <input_dir> --recursive

By default the pages are written to <input_dir>/split_pages/.
"""

import argparse
import os
import sys

from pikepdf import Pdf, PasswordError, PdfError


DEFAULT_OUTPUT_NAME = "split_pages"


def find_pdfs(input_dir, recursive, skip_dir):
    """Return the paths of all .pdf files in input_dir (sorted), excluding skip_dir."""
    skip_dir = os.path.abspath(skip_dir)
    found = []

    if recursive:
        for root, dirs, files in os.walk(input_dir):
            # Never descend into an output folder (this run's, or a default
            # split_pages folder from an earlier run), or already-split pages
            # would be split again into report-0-0.pdf, etc.
            dirs[:] = [d for d in dirs
                       if os.path.abspath(os.path.join(root, d)) != skip_dir
                       and d != DEFAULT_OUTPUT_NAME]
            for name in files:
                if name.lower().endswith(".pdf"):
                    found.append(os.path.join(root, name))
    else:
        for name in os.listdir(input_dir):
            path = os.path.join(input_dir, name)
            if os.path.isfile(path) and name.lower().endswith(".pdf"):
                found.append(path)

    return sorted(found)


def split_pdf(pdf_path, output_dir, overwrite):
    """Split one PDF into single-page PDFs. Returns the number of pages written."""
    base = os.path.splitext(os.path.basename(pdf_path))[0]
    written = 0

    with Pdf.open(pdf_path) as src:
        for i, page in enumerate(src.pages):
            out_path = os.path.join(output_dir, f"{base}-{i}.pdf")
            if os.path.exists(out_path) and not overwrite:
                continue  # already split on an earlier run

            out = Pdf.new()
            out.pages.append(page)
            out.save(out_path)
            written += 1

    return written


def main():
    parser = argparse.ArgumentParser(
        description="Split every PDF in a directory into one-page PDFs.")
    parser.add_argument("input_dir", help="directory containing the .pdf files")
    parser.add_argument("-o", "--output", default=None,
                        help="where to write the pages (default: <input_dir>/split_pages)")
    parser.add_argument("-r", "--recursive", action="store_true",
                        help="also split PDFs in subfolders")
    parser.add_argument("--overwrite", action="store_true",
                        help="replace page files that already exist")
    args = parser.parse_args()

    input_dir = args.input_dir
    if not os.path.isdir(input_dir):
        print(f"Error: '{input_dir}' is not a directory.", file=sys.stderr)
        return 1

    output_dir = args.output or os.path.join(input_dir, DEFAULT_OUTPUT_NAME)
    os.makedirs(output_dir, exist_ok=True)

    pdfs = find_pdfs(input_dir, args.recursive, output_dir)
    if not pdfs:
        print(f"No .pdf files found in '{input_dir}'.")
        return 0

    total_pages = 0
    failed = []

    for path in pdfs:
        # Mirror the subfolder layout so a/report.pdf and b/report.pdf
        # don't both write report-0.pdf into the same place.
        rel_dir = os.path.relpath(os.path.dirname(path), input_dir)
        dest = os.path.normpath(os.path.join(output_dir, rel_dir))
        os.makedirs(dest, exist_ok=True)
        try:
            pages = split_pdf(path, dest, args.overwrite)
            total_pages += pages
            print(f"{os.path.relpath(path, input_dir)}: {pages} page(s) saved")
        except PasswordError:
            failed.append((path, "password protected"))
        except PdfError as e:
            failed.append((path, f"could not read ({e})"))
        except OSError as e:
            failed.append((path, str(e)))

    print(f"\nDone: {len(pdfs) - len(failed)} PDF(s) split into "
          f"{total_pages} page file(s) in '{output_dir}'.")
    if failed:
        print(f"Skipped {len(failed)} PDF(s):")
        for path, reason in failed:
            print(f"  {path}: {reason}")

    return 0


if __name__ == "__main__":
    sys.exit(main())