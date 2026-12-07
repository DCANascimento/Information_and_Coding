#!/usr/bin/env python3
"""Compares rate-distortion curves written by rd_curve.sh (Bjontegaard metrics).

usage: scripts/bd_rate.py reference.csv other.csv [other2.csv ...] [--range LOW HIGH] [--per-file]

For each image, the points (PSNR, log bpp) form a curve. Two curves are compared
over the PSNR range they share, limited to [LOW, HIGH] dB (default 25 50, the
range where lossy coding is useful):

  BD-rate  mean change of the bitrate at equal PSNR, in %  (negative = fewer bits)
  BD-PSNR  mean change of the PSNR at equal bitrate, in dB (positive = better)

Results are averaged over the images present in both files, for all of them and
for each file type (pgm, ppm, ...). Between points the curves are interpolated
linearly. Adapted from tools/compare.py of the lab work 1 lossy audio codec;
only the Python standard library is used.
"""

import csv
import math
import sys


def read_curves(path):
    """{file: [(psnr, log_bpp), ...]} sorted by PSNR (infinite PSNR is skipped)."""
    curves = {}
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            psnr = float(row["psnr_db"])
            if math.isfinite(psnr):
                curves.setdefault(row["file"], []).append((psnr, math.log(float(row["bpp"]))))
    for points in curves.values():
        points.sort()
    return curves


def interpolate(points, x):
    """Piecewise-linear y(x), or None if x is outside the range of the points."""
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        if x0 <= x <= x1:
            return y0 if x1 == x0 else y0 + (y1 - y0) * (x - x0) / (x1 - x0)
    return None


def clip(points, low, high):
    """The part of the curve with low <= x <= high (the ends are interpolated)."""
    low = max(low, points[0][0])
    high = min(high, points[-1][0])
    if high <= low:
        return []
    inner = [(x, y) for x, y in points if low < x < high]
    return [(low, interpolate(points, low))] + inner + [(high, interpolate(points, high))]


def mean_difference(a, b):
    """Mean of b(x) - a(x) over the x range shared by both curves (exact integral)."""
    low = max(a[0][0], b[0][0])
    high = min(a[-1][0], b[-1][0])
    if high <= low:
        return None
    xs = sorted({low, high} | {x for x, _ in a + b if low < x < high})
    area = 0.0
    for x0, x1 in zip(xs, xs[1:]):
        d0 = interpolate(b, x0) - interpolate(a, x0)
        d1 = interpolate(b, x1) - interpolate(a, x1)
        area += (d0 + d1) / 2 * (x1 - x0)
    return area / (high - low)


def bd(base, other, low, high):
    """{file: (bd_rate_percent, bd_psnr_db)}"""
    swap = lambda points: sorted((y, x) for x, y in points)
    result = {}
    for name in sorted(base.keys() & other.keys()):
        a = clip(base[name], low, high)
        b = clip(other[name], low, high)
        if len(a) < 2 or len(b) < 2:
            continue
        log_rate = mean_difference(a, b)            # log bpp as a function of PSNR
        psnr = mean_difference(swap(a), swap(b))    # PSNR as a function of log bpp
        if log_rate is not None and psnr is not None:
            result[name] = (100 * (math.exp(log_rate) - 1), psnr)
    return result


def mean(values):
    return sum(values) / len(values)


def main():
    args = sys.argv[1:]
    low, high = 25.0, 50.0
    if "--range" in args:
        i = args.index("--range")
        low, high = float(args[i + 1]), float(args[i + 2])
        del args[i:i + 3]
    per_file = "--per-file" in args
    paths = [a for a in args if not a.startswith("--")]
    if len(paths) < 2:
        print(__doc__.strip().splitlines()[2], file=sys.stderr)
        sys.exit(1)

    base = read_curves(paths[0])
    print(f"Reference: {paths[0]}   (PSNR range {low:g}-{high:g} dB)\n")
    print("| compared with | images | BD-rate (%) | BD-PSNR (dB) |")
    print("|---|---|---:|---:|")

    for path in paths[1:]:
        result = bd(base, read_curves(path), low, high)
        groups = {"all": list(result.values())}
        for name, values in result.items():
            groups.setdefault(name.rsplit(".", 1)[-1], []).append(values)
        for group, values in groups.items():
            if values:
                print(f"| {path} | {group} ({len(values)}) "
                      f"| {mean([v[0] for v in values]):+.2f} | {mean([v[1] for v in values]):+.3f} |")
        if per_file:
            for name, (rate, psnr) in result.items():
                print(f"| | {name} | {rate:+.2f} | {psnr:+.3f} |")


if __name__ == "__main__":
    main()