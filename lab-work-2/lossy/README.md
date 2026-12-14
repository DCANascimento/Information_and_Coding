# lossy image codec

A lossy image codec for PGM, PPM and RAW (8 and 16-bit) images, written in C++17.
It combines an 8×8 DCT, deadzone quantization, context-adaptive binary arithmetic coding and a deblocking filter.

At equal PSNR (25–50 dB) it needs **47 % fewer bits than JPEG** and 19 % fewer than
JPEG XL, and matches **JPEG 2000** (−0.1 %).

## Requirements

- A C++17 compiler (`g++` or `clang++`) and `make`.
- For the scripts in `scripts/`, also `python3`, `matplotlib` and GNU `time`, plus the reference codecs for the comparison:

```bash
sudo apt install time python3-matplotlib libjpeg-turbo-progs libopenjp2-tools libjxl-tools
```

## Build and test

From `lab-work-2/lossy/`:

```bash
make          # builds img_lossy_enc, img_lossy_dec and img_psnr
make test     # encodes and decodes every image in ../datasets at q = 1, 50, 100
make clean    # removes the build, the programs and out/
```

## Usage

```bash
./img_lossy_enc [-q 1..100] [-v] [RAW options] input compressed
./img_lossy_dec compressed output
./img_psnr [RAW options] original decoded
```

`input` and `original` are binary PGM (P5) or PPM (P6) images with 8 or 16 bits per
sample, or RAW images.

| Option | Description | Default |
|---|---|---|
| `-q 1..100` | quality: 1 = smallest file, 100 = best quality | 75 |
| `-v` | print the size, bits per pixel and time | off |

**The decoder takes no options:** format, size, bit depth and byte order are stored in the
compressed file, and the image is written back in its original format.

**`img_psnr` prints the maximum error, the MSE and the PSNR (for PPM, also per channel).**

### RAW options (`img_lossy_enc` and `img_psnr`)

RAW files have no header, so their size must be given. PGM and PPM files need none of
these options.

| Option | Description | Default |
|---|---|---|
| `-rows R -cols C` | image size (required for RAW) | — |
| `-bpp 8\|16` | bits per sample | 8 |
| `-be` / `-le` | byte order of 16-bit samples | `-be` |

### Examples

The simplest use, with the default quality (75):

```bash
./img_lossy_enc ../datasets/imgs-pgm8/lena.pgm lena.icly
./img_lossy_dec lena.icly lena.pgm
```

This compresses `lena.pgm` from 262 KB to 68 KB (45 dB PSNR).

To choose the quality, print statistics and measure the result:

```bash
./img_lossy_enc -v -q 50 ../datasets/imgs-ppm/lena.ppm lena.icly
./img_lossy_dec lena.icly lena.ppm
./img_psnr ../datasets/imgs-ppm/lena.ppm lena.ppm
```

```
512x512, 3 channel(s), 8 bits, q=50 (step 17.959): 44513 bytes, 1.3584 bpp, 0.016 s
max_error 52  mse 17.501862  psnr 35.7000 dB  (R 37.2849  G 35.7891  B 34.4742)
```

For a RAW image, give the same RAW options to the encoder and to `img_psnr`:

```bash
RAW=../datasets/imgs-raw16/int20040906_00421872_img0-u16be-1x4200x2154.raw
./img_lossy_enc -q 50 -rows 4200 -cols 2154 -bpp 16 -be $RAW int.icly
./img_lossy_dec int.icly int.raw
./img_psnr -rows 4200 -cols 2154 -bpp 16 -be $RAW int.raw
```

## Reproducing the results

Run the scripts from `lab-work-2/lossy/`; they write their results inside it.

| Script | Description | Output |
|---|---|---|
| `scripts/rd_curve.sh out.csv [options]` | RD curve of our codec over the 19 PGM/PPM images: bpp, PSNR, time and memory | `results/rd/` |
| `scripts/rd_reference.sh codec out.csv` | the same for `jpeg`, `jpeg444`, `jpeg2000` or `jpegxl` | `results/rd/` |
| `scripts/bd_rate.py ref.csv other.csv` | BD-rate and BD-PSNR between curves | stdout |
| `scripts/cost.py a.csv [b.csv …]` | mean time and memory of the encoder and decoder | stdout |
| `scripts/estudo-comp.sh` | ablation study | `results/tables/estudo-comp.md` |
| `scripts/diagnose.sh` | where the bits go, and the error on the block borders | `results/tables/diagnosis.md` |
| `scripts/figures.sh` | RD figures and comparison tables from the CSVs | `results/figs/`, `results/tables/` |
| `scripts/deblock_crop.py out.pdf image` | crop of an image without and with deblocking | `results/figs/` |
| `scripts/kodak.sh` | validation on the 23 Kodak images | `results/rd/kodak/`, `results/tables/kodak.md` |
| `scripts/alternatives.sh` | rejected design alternatives (run `kodak.sh` first) | `results/tables/alternatives.md` |
| `scripts/block_size.py out.pdf` | loss against JPEG 2000 and effect of 16×16 blocks | `results/figs/` |
| `scripts/versions.sh` | measures v1 to v4 again, from the git history | `results/rd/` |
| `scripts/conditions.sh` | machine, system and codec versions | `results/tables/conditions.md` |
| `scripts/run_all.sh` | all of the above | `results/` |

To regenerate all the results:

```bash
REPEAT=1 scripts/run_all.sh    # about 17 minutes; without REPEAT, 3 runs of each measurement
```

`scripts/versions.sh` builds the earlier versions (v1 to v4) from the git history. The v4
curve can also be reproduced with `--no-deblock`.

### Experiment options

These options are not needed to compress images. The defaults are the best settings
measured. They exist to measure the codec.

| Option | Description | Default | Used by |
|---|---|---|---|
| `--no-color` | PPM: code R, G, B without the colour transform | off | `estudo-comp.sh` |
| `-z r` | quantizer rounding, 0 … 0.5 (0.5 = no deadzone) | 0.3 | `estudo-comp.sh` |
| `--no-centroid` | reconstruct at the middle of each quantization interval | off | `estudo-comp.sh` |
| `--no-deblock` | turn off the deblocking filter | off | `estudo-comp.sh`, `deblock_crop.py` |
| `--stats` | print the bits spent on each kind of symbol and their entropy | off | `diagnose.sh` |
| `img_psnr --blocks N` | also print the error on the borders of the N×N blocks and inside them | — | `diagnose.sh` |

## Project structure

```
include/     headers: image I/O, DCT, colour transform, arithmetic coder, codec interface
src/         codec, DCT and image I/O
programs/    img_lossy_enc, img_lossy_dec, img_psnr
tests/       test_codec.sh (make test)
scripts/     measurement, comparison and plotting scripts
results/
  rd/        RD curves (CSV) of every version and reference codec
  tables/    comparison, ablation and diagnosis tables (Markdown)
  figs/      RD curves and deblocking crops (PDF)
```