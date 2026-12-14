#!/usr/bin/env bash
# Measures again every version of the codec, from v1 to v4, so that all of them are
# timed under the same conditions. Each version is taken from the git history and
# built in out/versions/, without touching the working tree.
#
# usage: scripts/versions.sh      (writes results/rd/v1.csv ... v4.csv)
# REPEAT is passed on to rd_curve.sh.
set -eu
cd "$(dirname "$0")/.."

DATA=$(realpath ../datasets)
export IMAGES="$DATA/imgs-pgm8/*.pgm $DATA/imgs-ppm/*.ppm"

# version|commit
VERSIONS=(
    "v1|fec3702"
    "v2|c77336b"
    "v3|d399662"
    "v4|088ba09"
)

for entry in "${VERSIONS[@]}"; do
    name=${entry%%|*}
    commit=${entry#*|}
    copy=out/versions/$name
    echo "$name ($commit)" >&2

    rm -rf "$copy"
    mkdir -p "$copy"
    git archive "$commit" . | tar -x -C "$copy"
    mkdir -p "$copy/scripts"
    cp scripts/rd_curve.sh scripts/measure.sh "$copy/scripts/"
    make -s -C "$copy"
    "$copy/scripts/rd_curve.sh" "$(realpath results/rd/$name.csv)" 2> /dev/null
done
