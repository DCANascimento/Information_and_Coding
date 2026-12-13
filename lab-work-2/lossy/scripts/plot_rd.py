#!/usr/bin/env python3
"""Plots rate-distortion curves (PSNR as a function of the bitrate) from the CSV
files written by rd_curve.sh / rd_reference.sh.

usage: scripts/plot_rd.py output.pdf curve.csv [curve2.csv ...]
                          [--image NAME | --group all|pgm|ppm] [--title TEXT]

  curve.csv     one curve per file; its label is the file name without .csv,
                or LABEL=curve.csv to choose another one
  --image NAME  the curve of one image (e.g. lena.ppm)
  --group G     (default all) the mean curve of the images of that type that
                are in every file: for each value of the quality parameter,
                the mean bpp and the mean PSNR over those images
The output format follows the extension (.pdf, .png, .svg).
"""

import csv
import os
import sys

import matplotlib
matplotlib.use("Agg")                  # no display needed
import matplotlib.pyplot as plt

# Each codec keeps its colour and marker in every figure (the marker also tells
# the curves apart in black and white). Other names take the spare styles.
STYLES = {
    "v5_final":       ("#257de0", "o"),
    "v4":       ("#666666", "h"),
    "jpeg":     ("#f47230", "s"),
    "jpeg444":  ("#00b894", "D"),
    "jpeg2000": ("#f2a600", "^"),
    "jpegxl":   ("#ee7fac", "v"),
    "v1":       ("#008a17", "P"),
    "v2":       ("#6a4ce2", "X"),
    "v3":       ("#ec4647", "*"),
}
SPARE = [("#191919", "p")]


def style(label, used):
    """The fixed style of a known codec, or the first spare one not used yet."""
    if label in STYLES:
        return STYLES[label]
    free = [s for s in SPARE if s not in used]
    return free[0] if free else SPARE[0]


def read_points(path):
    """{file: {q: (bpp, psnr)}}, the q values in the order of the file."""
    points = {}
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            points.setdefault(row["file"], {})[row["q"]] = (float(row["bpp"]),
                                                            float(row["psnr_db"]))
    return points


def mean_curve(points, names):
    """[(bpp, psnr)]: for each q, the mean over the images of names."""
    curve = []
    for q in points[names[0]]:
        values = [points[n][q] for n in names if q in points[n]]
        if len(values) == len(names):
            curve.append((sum(v[0] for v in values) / len(values),
                          sum(v[1] for v in values) / len(values)))
    return sorted(curve)


def main():
    args = sys.argv[1:]
    options = {"--image": None, "--group": "all", "--title": None}
    rest = []
    i = 0
    while i < len(args):
        if args[i] in options and i + 1 < len(args):
            options[args[i]] = args[i + 1]
            i += 2
        else:
            rest.append(args[i])
            i += 1
    if len(rest) < 2:
        print(__doc__.strip().splitlines()[2], file=sys.stderr)
        return 1
    output, inputs = rest[0], rest[1:]

    series = []                         # (label, points)
    for item in inputs:
        label, _, path = item.rpartition("=")
        if not label:
            label = os.path.splitext(os.path.basename(path))[0]
        series.append((label, read_points(path)))

    group = options["--group"]
    if options["--image"]:
        names = [options["--image"]]
    else:
        common = set.intersection(*(set(c) for _, c in series))
        names = sorted(n for n in common if group == "all" or n.endswith("." + group))
    if not names or any(n not in c for n in names for _, c in series):
        print("no image is in every file", file=sys.stderr)
        return 1

    fig, ax = plt.subplots(figsize=(6.4, 4.4))
    used = []
    for label, points in series:
        color, marker = style(label, used)
        used.append((color, marker))
        if options["--image"]:
            curve = sorted(points[names[0]].values())
        else:
            curve = mean_curve(points, names)
        ax.plot([b for b, _ in curve], [p for _, p in curve], color=color, marker=marker,
                markersize=5, linewidth=2, label=label)

    ax.set_xscale("log")
    ax.set_xlabel("bitrate (bits per pixel, log scale)")
    ax.set_ylabel("PSNR (dB)")
    if options["--image"]:
        title = options["--image"]
    else:
        kind = "images" if group == "all" else group.upper() + " images"
        title = f"mean of {len(names)} {kind}"
    ax.set_title(options["--title"] or title, fontsize=11)
    ax.grid(True, which="both", color="#e0e0e0", linewidth=0.6)
    ax.set_axisbelow(True)
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    ax.legend(frameon=False, loc="upper left")
    fig.tight_layout()

    os.makedirs(os.path.dirname(output) or ".", exist_ok=True)
    fig.savefig(output)
    print(f"written: {output}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())