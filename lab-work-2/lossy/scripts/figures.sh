#!/usr/bin/env bash
# Regenerates every figure and table of the report from the CSV files already in
# results/rd/ (it does not run any codec): RD curves in results/figs/ and
# Markdown tables in results/tables/. Needs matplotlib (python3-matplotlib).
#
# usage: scripts/figures.sh
set -eu
cd "$(dirname "$0")/.."

R=results/rd
FIGS=results/figs
TABLES=results/tables
mkdir -p "$FIGS" "$TABLES"

OURS=$R/v5_final.csv
FAMILY="$R/jpeg.csv $R/jpeg444.csv $R/jpeg2000.csv $R/jpegxl.csv"
VERSIONS="$R/v1.csv $R/v2.csv $R/v3.csv $R/v4.csv $R/v5_final.csv"

# Comparison with the JPEG family: mean curves per image type and two examples.
# PGM images have no chroma, so jpeg444 is the same as jpeg there.
scripts/plot_rd.py $FIGS/family-ppm.pdf $OURS $FAMILY --group ppm
scripts/plot_rd.py $FIGS/family-pgm.pdf $OURS $R/jpeg.csv $R/jpeg2000.csv $R/jpegxl.csv --group pgm
scripts/plot_rd.py $FIGS/family-lena-ppm.pdf $OURS $FAMILY --image lena.ppm
scripts/plot_rd.py $FIGS/family-barbara-pgm.pdf $OURS $R/jpeg.csv $R/jpeg2000.csv $R/jpegxl.csv --image barbara.pgm

# Evolution of our codec
scripts/plot_rd.py $FIGS/versions-ppm.pdf $VERSIONS --group ppm
scripts/plot_rd.py $FIGS/versions-pgm.pdf $VERSIONS --group pgm

{
    echo "# Comparison with the JPEG family"
    echo
    echo "BD-rate of our codec relative to each reference (negative = we need fewer bits)."
    for ref in $FAMILY; do
        echo
        scripts/bd_rate.py "$ref" $OURS
    done
    echo
    echo "## By PSNR range, relative to JPEG 2000"
    for range in "25 32" "32 40" "40 50"; do
        echo
        scripts/bd_rate.py $R/jpeg2000.csv $OURS --range $range
    done
    echo
    echo "## Time and memory"
    echo
    scripts/cost.py $OURS $FAMILY
} > $TABLES/family.md

{
    echo "# Evolution of the codec"
    echo
    scripts/bd_rate.py $VERSIONS
    echo
    scripts/cost.py $VERSIONS
} > $TABLES/versions.md

echo "written: $FIGS/*.pdf, $TABLES/family.md, $TABLES/versions.md" >&2