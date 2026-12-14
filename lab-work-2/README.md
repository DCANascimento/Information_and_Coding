# lab work 2: image processing and coding

Image tools, a lossless image codec and a lossy image codec for PGM, PPM and RAW (8 and 16-bit) images, written in C++.

| Folder | Content |
|---|---|
| [`Part1_Images/`](Part1_Images/) | Part I: histograms, entropy, quantization and comparison of images |
| [`Codec_Lossless/`](Codec_Lossless/README.md) | Part II: lossless image codec |
| [`lossy/`](lossy/README.md) | Part III: lossy image codec and comparison with the JPEG family |
| `datasets/` | test images (PGM, PPM, RAW 8-bit, RAW 16-bit) |
| `report/` | report 1 (LaTeX) |
| `report_ai/` | report 2: use of AI tools (LaTeX) |

## Requirements

- `g++` with C++17 (Parts I and III) and C++20 (Part II), and `make`.
- Only for the measurement scripts of Part III: `python3`, matplotlib, GNU `time` and the
  reference codecs (see [`lossy/README.md`](lossy/README.md)).

On Debian/Ubuntu:

```bash
sudo apt install build-essential
```

## Build

```bash
make -C Part1_Images      # img_hist, img_quant, img_cmp in Part1_Images/bin/
make -C Codec_Lossless    # img_lossless_enc, img_lossless_dec
make -C lossy             # img_lossy_enc, img_lossy_dec, img_psnr
```

## Quick start

### Part I - image tools

Run from `Part1_Images/`. The programs take the name of an image in `../datasets/`
(not a path) and write their results to `Histograms/` and `Quants/`.

```bash
cd Part1_Images
./bin/img_hist lena.pgm 8                   # histogram (bin width 8) and entropy
./bin/img_quant lena.pgm 4                  # uniform quantization to 4 bits
./bin/img_cmp lena.pgm lena.pgm_quant_4.pgm # maximum error and PSNR
```

### Part II - lossless codec

```bash
cd Codec_Lossless
./img_lossless_enc ../datasets/imgs-pgm8/lena.pgm lena.iclc
./img_lossless_dec lena.iclc lena.pgm
cmp ../datasets/imgs-pgm8/lena.pgm lena.pgm   # no output: identical files
```

See [`Codec_Lossless/README.md`](Codec_Lossless/README.md) for PPM and RAW images.

### Part III - lossy codec

```bash
cd lossy
./img_lossy_enc -q 50 ../datasets/imgs-pgm8/lena.pgm lena.icly
./img_lossy_dec lena.icly lena.pgm
./img_psnr ../datasets/imgs-pgm8/lena.pgm lena.pgm
```

See [`lossy/README.md`](lossy/README.md) for the options, RAW images and the
scripts that reproduce the results.

## Reports

```bash
cd report && latexmk -pdf main.tex       # report 1
cd report_ai && latexmk -pdf main.tex    # report 2
```

Requires a LaTeX distribution (`sudo apt install texlive-full latexmk`).