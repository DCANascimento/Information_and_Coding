#!/usr/bin/env bash
# Ablation study: measures the codec with its default options (the baseline)
# and with one design decision switched off at a time, and writes a table with
# the BD-rate of each variant relative to the baseline (positive = the decision
# saves that many bits) and its time and memory.
#
# usage: scripts/estudo-comp.sh [table.md]   (default: results/tables/estudo-comp.md)
# Environment variables QUALITIES and IMAGES are passed on to rd_curve.sh.
# Each variant is a full RD curve, so this takes about 1 minute.
set -eu
cd "$(dirname "$0")/.."

table=${1:-results/tables/estudo-comp.md}
DIR=results/rd/estudo-comp

# name|encoder options
CONFIGS=(
    "baseline|"
    "no-color|--no-color"
    "no-deadzone|-z 0.5"
    "no-centroid|--no-centroid"
    "no-deadzone-no-centroid|-z 0.5 --no-centroid"
    "no-deblock|--no-deblock"
)

mkdir -p "$DIR" "$(dirname "$table")"
csvs=()
for config in "${CONFIGS[@]}"; do
    name=${config%%|*}
    options=${config#*|}
    echo "$name: ${options:-(default options)}" >&2
    # $options is not quoted, so that it splits into separate arguments
    scripts/rd_curve.sh "$DIR/$name.csv" $options 2> /dev/null
    csvs+=("$DIR/$name.csv")
done

{
    echo "# Ablation study"
    echo
    scripts/bd_rate.py "${csvs[@]}"
    echo
    scripts/cost.py "${csvs[@]}"
} > "$table"
cat "$table"