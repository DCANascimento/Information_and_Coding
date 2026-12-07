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
set -eu
cd "$(dirname "$0")/.."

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

# now_ns: current time in nanoseconds
now_ns() {
    date +%s%N
}

for f in $IMAGES; do
    name=$(basename "$f")
    ext=${name##*.}

    for q in $QUALITIES; do
        # GNU time writes the peak memory (KB) to a file; the time is measured
        # here, in ms, because GNU time only has a resolution of 10 ms.
        t0=$(now_ns)
        /usr/bin/time -f "%M" -o "$OUT/enc.mem" \
            ./img_lossy_enc -v -q "$q" "$@" "$f" "$OUT/c.icly" > "$OUT/enc.log"
        t1=$(now_ns)
        /usr/bin/time -f "%M" -o "$OUT/dec.mem" \
            ./img_lossy_dec "$OUT/c.icly" "$OUT/d.$ext"
        t2=$(now_ns)

        bpp=$(grep -o '[0-9.]* bpp' "$OUT/enc.log" | cut -d' ' -f1)
        psnr=$(./img_psnr "$f" "$OUT/d.$ext" | awk '{ print $6 }')
        enc_ms=$(( (t1 - t0) / 1000000 ))
        dec_ms=$(( (t2 - t1) / 1000000 ))

        echo "$name,$q,$bpp,$psnr,$enc_ms,$dec_ms,$(< "$OUT/enc.mem"),$(< "$OUT/dec.mem")" >> "$csv"
    done
    echo "  $name" >&2
done
echo "written: $csv" >&2