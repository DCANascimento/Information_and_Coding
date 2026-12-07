#!/usr/bin/env bash
# Encodes and decodes every image of the datasets at a few qualities and checks
# that: decoding works, the file grows and the PSNR rises with the quality, and
# the PSNR at the highest quality is at least MIN_PSNR.
set -u
cd "$(dirname "$0")/.."

DATA=../datasets
OUT=out/test_codec
QUALITIES=(1 50 100)
MIN_PSNR=45
mkdir -p "$OUT"
failures=0

# Colours only when writing to a terminal (not when the output goes to a file).
if [[ -t 1 ]]; then
    GREEN=$'\e[32m' RED=$'\e[31m' RESET=$'\e[0m'
else
    GREEN='' RED='' RESET=''
fi

# greater <a> <b>: true if a > b (decimal numbers)
greater() {
    awk -v a="$1" -v b="$2" 'BEGIN { exit !(a > b) }'
}

# check <input> [RAW options...]
check() {
    local input=$1
    shift
    local name results="" passed=1 previousBpp=-1 previousPsnr=-1 q bpp psnr
    name=$(basename "$input")

    for q in "${QUALITIES[@]}"; do
        if ! bpp=$(./img_lossy_enc -v -q "$q" "$@" "$input" "$OUT/$name.icly" |
                   grep -o '[0-9.]* bpp' | cut -d' ' -f1) ||
           ! ./img_lossy_dec "$OUT/$name.icly" "$OUT/$name" ||
           ! psnr=$(./img_psnr "$@" "$input" "$OUT/$name" | awk '{ print $6 }'); then
            passed=0
            results+="  q=$q: error"
            break
        fi

        greater "$bpp" "$previousBpp" && greater "$psnr" "$previousPsnr" || passed=0
        previousBpp=$bpp
        previousPsnr=$psnr
        results+=$(printf '  q=%-3s %7.3f bpp %6.2f dB' "$q" "$bpp" "$psnr")
    done

    [[ $passed == 1 ]] && greater "$previousPsnr" "$MIN_PSNR" || passed=0

    if [[ $passed == 1 ]]; then
        echo "${GREEN}ok${RESET}    $name$results"
    else
        echo "${RED}FAIL${RESET}  $name$results"
        failures=$((failures + 1))
    fi
}

for f in "$DATA"/imgs-pgm8/*.pgm "$DATA"/imgs-ppm/*.ppm; do
    check "$f"
done

# RAW 8 bits: name ends in <cols>x<rows>.raw (e.g. barbara_512x512.raw).
for f in "$DATA"/imgs-raw8/*.raw; do
    [[ -e $f ]] || continue
    [[ $(basename "$f") =~ ([0-9]+)x([0-9]+)\.raw$ ]] || continue
    check "$f" -cols "${BASH_REMATCH[1]}" -rows "${BASH_REMATCH[2]}"
done

# RAW 16 bits: name ends in -u16be-1x<rows>x<cols>.raw or _u16be-1x<rows>x<cols>.raw
# (channels x rows x cols).
for f in "$DATA"/imgs-raw16/*.raw; do
    [[ $(basename "$f") =~ [-_]u16be-1x([0-9]+)x([0-9]+)\.raw$ ]] || continue
    check "$f" -rows "${BASH_REMATCH[1]}" -cols "${BASH_REMATCH[2]}" -bpp 16 -be
done

if ((failures == 0)); then
    echo "${GREEN}all passed${RESET}"
else
    echo "${RED}$failures failure(s)${RESET}"
fi
exit $((failures > 0))