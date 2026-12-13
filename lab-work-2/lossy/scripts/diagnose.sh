#!/usr/bin/env bash
# Diagnosis of the codec: where the bits go and where the error is. For each
# quality, encodes every image with --stats and compares the decoded image with
# img_psnr --blocks 8, then writes three tables (sums or means over the images):
#   1. bits of each kind of symbol (DC, last, zero and non-zero AC coefficients)
#   2. those bits against the empirical entropy of the same symbols
#   3. the error on the borders of the 8x8 blocks against the error inside them,
#      and the PSNR gain if the borders had the error of the inside (an upper
#      bound for a deblocking filter)
#
# usage: scripts/diagnose.sh [table.md]   (default: results/tables/diagnosis.md)
# Environment variables (optional):
#   QUALITIES  qualities to test (default: 10 30 50 70 90)
#   IMAGES     PGM/PPM images to use (default: all of imgs-pgm8 and imgs-ppm)
set -eu
cd "$(dirname "$0")/.."

table=${1:-results/tables/diagnosis.md}
DATA=../datasets
QUALITIES=${QUALITIES:-"10 30 50 70 90"}
IMAGES=${IMAGES:-"$DATA/imgs-pgm8/*.pgm $DATA/imgs-ppm/*.ppm"}
OUT=out/diagnose
mkdir -p "$OUT" "$(dirname "$table")"

# One line per image and quality with all the "key value" pairs printed by the
# encoder and img_psnr; "section:" words tell apart keys with the same name.
lines=$OUT/lines.txt
: > "$lines"
for q in $QUALITIES; do
    for f in $IMAGES; do
        name=$(basename "$f")
        ext=${name##*.}
        ./img_lossy_enc --stats -q "$q" "$f" "$OUT/c.icly" > "$OUT/stats.txt"
        ./img_lossy_dec "$OUT/c.icly" "$OUT/d.$ext"
        echo "q $q $(tr '\n' ' ' < "$OUT/stats.txt") psnr: $(./img_psnr --blocks 8 "$f" "$OUT/d.$ext" | tr '\n' ' ')" >> "$lines"
    done
    echo "  q=$q" >&2
done

awk '
{
    q = $2
    if (!(q in images))
        order[++nq] = q
    images[q]++
    section = ""
    delete line
    for (i = 3; i < NF; i++) {
        if ($i ~ /:$/) { section = $i; continue }
        if ($(i + 1) ~ /^[0-9.]+$/) { line[section $i] = $(i + 1); sum[q, section $i] += $(i + 1); i++ }
    }
    # PSNR gain if the whole image had the error of the inside of the blocks
    if (line["psnr:inside_mse"] > 0)
        gain[q] += 10 * log(line["psnr:mse"] / line["psnr:inside_mse"]) / log(10)
}
function pct(a, b) { return b > 0 ? 100 * a / b : 0 }
END {
    print "# Diagnosis of the codec"
    print ""
    print "Sums over " images[order[1]] " images for each quality."
    print ""
    print "## Where the bits go"
    print ""
    print "| q | DC | last | AC = 0 | AC != 0 | bits per AC = 0 | empty blocks |"
    print "|---:|---:|---:|---:|---:|---:|---:|"
    for (k = 1; k <= nq; k++) {
        q = order[k]; t = sum[q, "bits:total"]
        printf "| %s | %.1f %% | %.1f %% | %.1f %% | %.1f %% | %.2f | %.1f %% |\n", q,
               pct(sum[q, "bits:dc"], t), pct(sum[q, "bits:last"], t),
               pct(sum[q, "bits:ac_zero"], t), pct(sum[q, "bits:ac_nonzero"], t),
               sum[q, "bits:ac_zero"] / sum[q, "symbols:ac_zero"],
               pct(sum[q, "symbols:empty"], sum[q, "symbols:blocks"])
    }
    print ""
    print "## Bits against the entropy of the symbols"
    print ""
    print "| q | bits | entropy | an ideal coder saves | DC | last | AC |"
    print "|---:|---:|---:|---:|---:|---:|---:|"
    for (k = 1; k <= nq; k++) {
        q = order[k]
        printf "| %s | %d | %d | %.1f %% | %.1f %% | %.1f %% | %.1f %% |\n", q,
               sum[q, "bits:total"], sum[q, "entropy:total"],
               100 - pct(sum[q, "entropy:total"], sum[q, "bits:total"]),
               100 - pct(sum[q, "entropy:dc"], sum[q, "bits:dc"]),
               100 - pct(sum[q, "entropy:last"], sum[q, "bits:last"]),
               100 - pct(sum[q, "entropy:ac"], sum[q, "bits:ac_zero"] + sum[q, "bits:ac_nonzero"])
    }
    print ""
    print "## Error on the block borders (means over the images)"
    print ""
    print "| q | border MSE | inside MSE | ratio | PSNR gain if borders = inside |"
    print "|---:|---:|---:|---:|---:|"
    for (k = 1; k <= nq; k++) {
        q = order[k]; n = images[q]
        printf "| %s | %.2f | %.2f | %.2f | %.2f dB |\n", q, sum[q, "psnr:border_mse"] / n,
               sum[q, "psnr:inside_mse"] / n, sum[q, "psnr:border_mse"] / sum[q, "psnr:inside_mse"],
               gain[q] / n
    }
}' "$lines" > "$table"
cat "$table"