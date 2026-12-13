#!/usr/bin/env python3
"""Shows the effect of the deblocking filter: a magnified crop of an image
(original, decoded without the filter, decoded with it) at one quality.

usage: scripts/deblock_crop.py output.pdf image.pgm|image.ppm [-q Q] [--box X Y SIZE]

  -q Q          quality (default 10, a low bitrate, where blocking is visible)
  --box X Y S   the S x S crop with its top-left corner at column X, row Y;
                by default, the 64 x 64 crop where the filter reduces the
                squared error the most
The bpp and PSNR shown are those of the whole image.
The output format follows the extension (.pdf, .png). 8-bit images only.
"""

import os
import subprocess
import sys

import matplotlib
matplotlib.use("Agg")                  # no display needed
import matplotlib.pyplot as plt
import numpy as np
from PIL import Image

OUT = "out/crop"                       # temporary files (ignored by git)
SIZE = 64


def usage():
    sys.exit(__doc__.strip())


def run(*args):
    subprocess.run(args, check=True, stdout=subprocess.DEVNULL)


def code(image, quality, options, name):
    """Encodes and decodes the image; returns the decoded samples and the bpp."""
    ext = os.path.splitext(image)[1]
    compressed = os.path.join(OUT, name + ".icly")
    decoded = os.path.join(OUT, name + ext)
    run("./img_lossy_enc", "-q", str(quality), *options, image, compressed)
    run("./img_lossy_dec", compressed, decoded)
    samples = np.asarray(Image.open(decoded), dtype=np.float64)
    bpp = 8 * os.path.getsize(compressed) / (samples.shape[0] * samples.shape[1])
    return samples, bpp


def psnr(a, b):
    return 10 * np.log10(255 ** 2 / np.mean((a - b) ** 2))


def best_box(original, plain, filtered, size):
    """Top-left corner of the size x size crop, aligned to the 8 x 8 blocks,
    where the filter removes the most squared error."""
    gain = (plain - original) ** 2 - (filtered - original) ** 2
    if gain.ndim == 3:
        gain = gain.sum(axis=2)
    # Sum of the gain in every window, with a summed-area table
    table = np.pad(gain.cumsum(0).cumsum(1), ((1, 0), (1, 0)))
    best, corner = -np.inf, (0, 0)
    for y in range(0, gain.shape[0] - size + 1, 8):
        for x in range(0, gain.shape[1] - size + 1, 8):
            total = (table[y + size, x + size] - table[y, x + size]
                     - table[y + size, x] + table[y, x])
            if total > best:
                best, corner = total, (x, y)
    return corner


def main():
    args = sys.argv[1:]
    quality, box = 10, None
    files = []
    i = 0
    while i < len(args):
        if args[i] == "-q" and i + 1 < len(args):
            quality = int(args[i + 1])
            i += 2
        elif args[i] == "--box" and i + 3 < len(args):
            box = tuple(int(v) for v in args[i + 1:i + 4])
            i += 4
        elif args[i].startswith("-"):
            usage()
        else:
            files.append(args[i])
            i += 1
    if len(files) != 2:
        usage()
    output, image = files

    os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
    os.makedirs(OUT, exist_ok=True)
    original = np.asarray(Image.open(image), dtype=np.float64)
    plain, bpp_plain = code(image, quality, ["--no-deblock"], "no-deblock")
    filtered, bpp = code(image, quality, [], "deblock")

    x, y, size = box if box else (*best_box(original, plain, filtered, SIZE), SIZE)
    panels = [
        (f"{os.path.basename(image)}, q={quality}\n{size}x{size} crop at ({x}, {y})", original),
        (f"without deblocking\n{bpp_plain:.3f} bpp, {psnr(original, plain):.2f} dB", plain),
        (f"with deblocking\n{bpp:.3f} bpp, {psnr(original, filtered):.2f} dB", filtered),
    ]

    fig, axes = plt.subplots(1, 3, figsize=(9, 3.4))
    for ax, (title, samples) in zip(axes, panels):
        crop = samples[y:y + size, x:x + size].astype(np.uint8)
        # nearest: each sample becomes a square, so the block edges stay sharp
        ax.imshow(crop, cmap="gray", vmin=0, vmax=255, interpolation="nearest")
        ax.set_title(title, fontsize=10)
        ax.set_xticks([])
        ax.set_yticks([])
    fig.tight_layout()
    os.makedirs(os.path.dirname(output) or ".", exist_ok=True)
    fig.savefig(output, dpi=200)
    print(f"written: {output} (crop at x={x} y={y}, size {size})")


if __name__ == "__main__":
    main()