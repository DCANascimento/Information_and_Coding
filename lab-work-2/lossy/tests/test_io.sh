#!/usr/bin/env bash
# Encodes and decodes every image of the datasets and checks that nothing changed.
# (Only meaningful while the codec is version 0, which stores the samples as they are.)
set -u
cd "$(dirname "$0")/.."

DATA=../datasets
OUT=out/test_io
mkdir -p "$OUT"
failures=0

# Colours only when writing to a terminal (not when the output goes to a file).
if [[ -t 1 ]]; then
    GREEN=$'\e[32m' RED=$'\e[31m' RESET=$'\e[0m'
else
    GREEN='' RED='' RESET=''
fi

# roundtrip <input> [RAW options...]
roundtrip() {
    local input=$1
    shift
    local name
    name=$(basename "$input")

    if ./img_lossy_enc "$@" "$input" "$OUT/$name.icly" &&
       ./img_lossy_dec "$OUT/$name.icly" "$OUT/$name" &&
       ./img_psnr "$@" "$input" "$OUT/$name" | grep -q '^max_error 0 '; then
        echo "${GREEN}ok${RESET}    $name"
    else
        echo "${RED}FAIL${RESET}  $name"
        failures=$((failures + 1))
    fi
}

for f in "$DATA"/imgs-pgm8/*.pgm "$DATA"/imgs-ppm/*.ppm; do
    roundtrip "$f"
done

# RAW 8 bits: name ends in <cols>x<rows>.raw (e.g. barbara_512x512.raw).
for f in "$DATA"/imgs-raw8/*.raw; do
    [[ -e $f ]] || continue
    [[ $(basename "$f") =~ ([0-9]+)x([0-9]+)\.raw$ ]] || continue
    roundtrip "$f" -cols "${BASH_REMATCH[1]}" -rows "${BASH_REMATCH[2]}"
done

# RAW 16 bits: name ends in -u16be-1x<rows>x<cols>.raw or _u16be-1x<rows>x<cols>.raw
# (channels x rows x cols).
for f in "$DATA"/imgs-raw16/*.raw; do
    [[ $(basename "$f") =~ [-_]u16be-1x([0-9]+)x([0-9]+)\.raw$ ]] || continue
    roundtrip "$f" -rows "${BASH_REMATCH[1]}" -cols "${BASH_REMATCH[2]}" -bpp 16 -be
done

if ((failures == 0)); then
    echo "${GREEN}all passed${RESET}"
else
    echo "${RED}$failures failure(s)${RESET}"
fi
exit $((failures > 0))