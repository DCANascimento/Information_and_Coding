#!/usr/bin/env bash
# Validation on the 23 Kodak images of ../datasets/imgs-ppm/kodak, which were not
# used to choose any parameter of the codec: RD curves of our codec and of the
# JPEG family, and a table with the BD-rates, by PSNR range, and the costs.
#
# usage: scripts/kodak.sh [table.md]   (default: results/tables/kodak.md)
# REPEAT is passed on to the scripts that measure.
set -eu
cd "$(dirname "$0")/.."

table=${1:-results/tables/kodak.md}
DIR=results/rd/kodak
IMGS=out/kodak
mkdir -p "$DIR" "$IMGS" "$(dirname "$table")"

# The images are compressed with gzip (the .ppm files of that folder are copies).
for gz in ../datasets/imgs-ppm/kodak/*.ppm.gz; do
    number=$(basename "$gz" | cut -d. -f1)
    gunzip -c "$gz" > "$IMGS/kodak$number.ppm"
done
export IMAGES="$IMGS/*.ppm"

scripts/rd_curve.sh $DIR/v5_final.csv 2> /dev/null
scripts/rd_curve.sh $DIR/v4.csv --no-deblock 2> /dev/null
refs=()
for codec in jpeg jpeg444 jpeg2000 jpegxl; do
    echo "$codec" >&2
    scripts/rd_reference.sh $codec $DIR/$codec.csv 2> /dev/null
    refs+=("$DIR/$codec.csv")
done

{
    echo "# Validation on the Kodak images"
    echo
    echo "BD-rate of our codec relative to each reference (negative = we need fewer bits)."
    for range in "25 50" "25 32" "32 40" "40 50"; do
        for ref in "${refs[@]}" $DIR/v4.csv; do
            echo
            scripts/bd_rate.py "$ref" $DIR/v5_final.csv --range $range
        done
    done
    echo
    echo "## Time and memory"
    echo
    scripts/cost.py $DIR/v5_final.csv "${refs[@]}"
} > "$table"

scripts/plot_rd.py results/figs/family-kodak.pdf $DIR/v5_final.csv "${refs[@]}" \
    --title "mean of 23 Kodak images"
echo "written: $table, results/figs/family-kodak.pdf" >&2
