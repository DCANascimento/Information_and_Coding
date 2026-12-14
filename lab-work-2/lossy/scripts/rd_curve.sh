#!/usr/bin/env bash
# Rate-distortion curve of the codec: encodes and decodes a set of images at
# several qualities and writes one CSV row per image and quality, with the
# bits per pixel, the PSNR, and the time and peak memory of encoder and decoder.
#
# usage: scripts/rd_curve.sh output.csv [encoder options...]
#   e.g. scripts/rd_curve.sh results/rd/v2.csv
#        scripts/rd_curve.sh results/rd/v2-no-color.csv --no-color
# Environment variables (optional):
#   QUALITIES  qualities to test 
#   IMAGES     PGM/PPM images to use (default: all of imgs-pgm8 and imgs-ppm)
#   REPEAT     runs of each measurement; the fastest is kept (default: 1)
set -eu
cd "$(dirname "$0")/.."
source scripts/measure.sh

if [[ $# -lt 1 ]]; then
    echo "usage: $0 output.csv [encoder options...]" >&2
    exit 1
fi
csv=$1
shift

DATA=../datasets
QUALITIES=${QUALITIES:-"1 5 10 20 30 40 50 60 70 80 90 100"}
IMAGES=${IMAGES:-"$DATA/imgs-pgm8/*.pgm $DATA/imgs-ppm/*.ppm"}
OUT=out/rd
mkdir -p "$OUT" "$(dirname "$csv")"

echo "file,q,bpp,psnr_db,enc_ms,dec_ms,enc_kb,dec_kb" > "$csv"

for f in $IMAGES; do
    name=$(basename "$f")
    ext=${name##*.}

    for q in $QUALITIES; do
        measure ./img_lossy_enc -v -q "$q" "$@" "$f" "$OUT/c.icly"
        enc_ms=$ms enc_kb=$kb
        bpp=$(grep -o '[0-9.]* bpp' "$OUT/log" | cut -d' ' -f1)

        measure ./img_lossy_dec "$OUT/c.icly" "$OUT/d.$ext"
        dec_ms=$ms dec_kb=$kb

        psnr=$(./img_psnr "$f" "$OUT/d.$ext" | awk '{ print $6 }')
        echo "$name,$q,$bpp,$psnr,$enc_ms,$dec_ms,$enc_kb,$dec_kb" >> "$csv"
    done
    echo "  $name" >&2
done
echo "written: $csv" >&2