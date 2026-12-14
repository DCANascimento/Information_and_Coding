#!/usr/bin/env bash
# Repeats every measurement of the report, in order. Close the other programs and
# plug the computer in first: the times depend on it (the sizes and PSNR do not).
#
# usage: scripts/run_all.sh
# Environment variable REPEAT: runs of each measurement (default here: 3).
set -eu
cd "$(dirname "$0")/.."
export REPEAT=${REPEAT:-3}

make -s
scripts/conditions.sh
scripts/versions.sh
scripts/rd_curve.sh results/rd/v5_final.csv 2> /dev/null
for codec in jpeg jpeg444 jpeg2000 jpegxl; do
    echo "$codec" >&2
    scripts/rd_reference.sh $codec results/rd/$codec.csv 2> /dev/null
done
scripts/estudo-comp.sh > /dev/null
scripts/kodak.sh
scripts/diagnose.sh > /dev/null
scripts/figures.sh

# Only sizes and PSNR matter here, so one run is enough.
REPEAT=1 scripts/alternatives.sh
scripts/block_size.py results/figs/block-size.pdf
