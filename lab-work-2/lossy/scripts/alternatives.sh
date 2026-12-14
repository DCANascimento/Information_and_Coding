#!/usr/bin/env bash
# Design alternatives that were tested and rejected. The codec has no options for
# them: this script copies it to out/alternatives, applies there
# experiments/alternatives.patch, which reads them from environment variables, and
# measures one RD curve for each. The deblocking filter is off, so every variant is
# compared with v4 and only the alternative changes.
#
# usage: scripts/alternatives.sh [table.md]   (default: results/tables/alternatives.md)
# Run scripts/kodak.sh first (it extracts the Kodak images). Takes about 10 minutes.
set -eu
cd "$(dirname "$0")/.."

table=${1:-results/tables/alternatives.md}
DIR=results/rd/alternatives
COPY=out/alternatives
DATA=$(realpath ../datasets)
KODAK=$(realpath out/kodak)

# name|environment variables
CONFIGS=(
    "v4|"
    "block4|ALT_BLOCK=4"
    "block16|ALT_BLOCK=16"
    "ycbcr|ALT_YCBCR=1"
    "chroma1.25|ALT_CHROMA=1.25"
    "chroma1.5|ALT_CHROMA=1.5"
    "chroma2|ALT_CHROMA=2"
    "dc-left|ALT_MED=0"
    "no-contexts|ALT_CONTEXTS=0"
    "no-contexts-dc-left|ALT_CONTEXTS=0 ALT_MED=0"
    "neighbour-contexts|ALT_NEIGHBOURS=1"
    "rates-3-6|ALT_FAST=3 ALT_SLOW=6"
    "rates-4-6|ALT_FAST=4 ALT_SLOW=6"
    "rates-5-8|ALT_FAST=5 ALT_SLOW=8"
)

rm -rf "$COPY"
mkdir -p "$COPY" "$DIR" "$(dirname "$table")"
cp -r Makefile include src programs scripts "$COPY"
patch -s -p1 -d "$COPY" < experiments/alternatives.patch
make -s -C "$COPY"

# measure_all images suffix: one curve per configuration, in DIR/name+suffix.csv
measure_all() {
    csvs=()
    for config in "${CONFIGS[@]}"; do
        name=${config%%|*}
        csv=$DIR/$name$2.csv
        echo "$name$2" >&2
        # The variables are not quoted, so that they split into separate arguments
        env ${config#*|} IMAGES="$1" \
            "$COPY/scripts/rd_curve.sh" "$(realpath "$csv")" --no-deblock 2> /dev/null
        csvs+=("$csv")
    done
}

{
    echo "# Rejected alternatives"
    echo
    echo "BD-rate relative to v4 (positive = worse). Their times are not comparable"
    echo "with those of the codec, because the copy reads environment variables."
    for set in "The 19 test images||$DATA/imgs-pgm8/*.pgm $DATA/imgs-ppm/*.ppm" \
               "The 23 Kodak images|-kodak|$KODAK/*.ppm"; do
        IFS='|' read -r title suffix images <<< "$set"
        measure_all "$images" "$suffix"
        for range in "25 50" "25 32" "32 40" "40 50"; do
            echo
            echo "## $title, $range dB"
            echo
            scripts/bd_rate.py "${csvs[@]}" --range $range
        done
    done
} > "$table"
echo "written: $table" >&2
