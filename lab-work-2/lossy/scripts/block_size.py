#!/usr/bin/env python3
"""Why do we lose to JPEG 2000 in some images? Compares, image by image, our
BD-rate against JPEG 2000 with the BD-rate of 16x16 blocks against 8x8 blocks, at
low rates (25-32 dB). If the images where we lose are those where larger blocks
would help, the fixed 8x8 block is the likely reason.

usage: scripts/block_size.py output.pdf
Reads the curves written by rd_reference.sh, kodak.sh and alternatives.sh, and
prints Spearman's rank correlation of each set (-1 = exactly opposite orders).
"""
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

from bd_rate import bd, read_curves

LOW, HIGH = 25.0, 32.0
R = "results/rd/"
# label, our curves, JPEG 2000, 8x8 blocks, 16x16 blocks, colour, marker
SETS = [
    ("19 test images", R + "v5_final.csv", R + "jpeg2000.csv",
     R + "alternatives/v4.csv", R + "alternatives/block16.csv", "#257de0", "o"),
    ("23 Kodak images", R + "kodak/v5_final.csv", R + "kodak/jpeg2000.csv",
     R + "alternatives/v4-kodak.csv", R + "alternatives/block16-kodak.csv", "#f37231", "s"),
]


def rates(reference, other):
    """{file: BD-rate in %}"""
    result = bd(read_curves(reference), read_curves(other), LOW, HIGH)
    return {name: rate for name, (rate, _) in result.items()}


def ranks(values):
    order = sorted(values)
    return [order.index(v) for v in values]


def correlation(x, y):
    mx, my = sum(x) / len(x), sum(y) / len(y)
    cov = sum((a - mx) * (b - my) for a, b in zip(x, y))
    return cov / (sum((a - mx) ** 2 for a in x) * sum((b - my) ** 2 for b in y)) ** 0.5


def main():
    if len(sys.argv) != 2:
        print(__doc__.strip().splitlines()[-3], file=sys.stderr)
        return 1

    fig, ax = plt.subplots(figsize=(5.2, 3.8))
    for label, ours, jpeg2000, block8, block16, colour, marker in SETS:
        loss = rates(jpeg2000, ours)
        gain = rates(block8, block16)
        names = sorted(loss.keys() & gain.keys())
        x = [gain[n] for n in names]
        y = [loss[n] for n in names]
        rho = correlation(ranks(x), ranks(y))
        print(f"{label}: Spearman {rho:.2f}, {sum(v < 0 for v in x)} of {len(x)} better with 16x16")
        ax.scatter(x, y, s=26, color=colour, marker=marker, edgecolor="white", linewidth=0.6,
                   label=f"{label} (rank correlation {rho:.2f})".replace("-", "−"))

    ax.axhline(0, color="#888888", linewidth=0.8)
    ax.axvline(0, color="#888888", linewidth=0.8)
    ax.set_xlabel("16×16 against 8×8 blocks, BD-rate (%)")
    ax.set_ylabel("ours against JPEG 2000, BD-rate (%)")
    ax.set_title(f"{LOW:g}–{HIGH:g} dB, one point per image", fontsize=10)
    ax.grid(True, color="#e6e6e6", linewidth=0.6)
    ax.set_axisbelow(True)
    ax.spines[["top", "right"]].set_visible(False)
    ax.legend(frameon=False, fontsize=8, loc="upper center", bbox_to_anchor=(0.5, -0.16))
    fig.savefig(sys.argv[1], bbox_inches="tight")
    return 0


if __name__ == "__main__":
    sys.exit(main())
