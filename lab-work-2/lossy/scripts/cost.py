#!/usr/bin/env python3
"""Compression and decompression cost of one or more codecs, from the CSV files
written by rd_curve.sh / rd_reference.sh: mean time and mean and peak memory of
the encoder and of the decoder, over all images and quality parameters.

usage: scripts/cost.py results.csv [results2.csv ...]
"""
import csv
import os
import sys


def main():
    if len(sys.argv) < 2:
        print(__doc__.strip().splitlines()[-1], file=sys.stderr)
        return 1

    print("| codec | runs | enc (ms) | dec (ms) | enc mem (MB) | dec mem (MB) | peak enc / dec (MB) |")
    print("|---|---:|---:|---:|---:|---:|---:|")
    for path in sys.argv[1:]:
        with open(path, newline="") as f:
            rows = list(csv.DictReader(f))
        if not rows:
            continue

        def mean(key):
            return sum(float(r[key]) for r in rows) / len(rows)

        def peak(key):
            return max(float(r[key]) for r in rows)

        name = os.path.splitext(os.path.basename(path))[0]
        print(f"| {name} | {len(rows)} | {mean('enc_ms'):.1f} | {mean('dec_ms'):.1f} "
              f"| {mean('enc_kb') / 1024:.1f} | {mean('dec_kb') / 1024:.1f} "
              f"| {peak('enc_kb') / 1024:.1f} / {peak('dec_kb') / 1024:.1f} |")
    return 0


if __name__ == "__main__":
    sys.exit(main())