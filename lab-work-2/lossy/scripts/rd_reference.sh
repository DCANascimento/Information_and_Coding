#!/usr/bin/env bash
# Rate-distortion curve of a reference codec of the JPEG family, in the same CSV
# format as rd_curve.sh (the "q" column holds the codec's own parameter), so the
# results can be compared with scripts/bd_rate.py.
#
# usage: scripts/rd_reference.sh codec output.csv
#   codec: jpeg      libjpeg-turbo, cjpeg -quality Q -optimize (default 4:2:0 chroma)
#          jpeg444   the same without chroma subsampling
#          jpeg2000  OpenJPEG, opj_compress -I (9/7 wavelet) -r compression ratio
#          jpegxl    libjxl, cjxl -d butteraugli distance
#   e.g. scripts/rd_reference.sh jpeg2000 results/rd/jpeg2000.csv
# Environment variables (optional):
#   PARAMS  codec parameters to test (default: a range from about 23 to 50+ dB)
#   IMAGES  PGM/PPM images to use (default: all of imgs-pgm8 and imgs-ppm)
# All codecs run single-threaded, like ours, so the times are comparable.
set -eu
cd "$(dirname "$0")/.."

if [[ $# -ne 2 ]]; then
    echo "usage: $0 jpeg|jpeg444|jpeg2000|jpegxl output.csv" >&2
    exit 1
fi
codec=$1
csv=$2

case $codec in
    jpeg|jpeg444) default="5 10 20 30 40 50 60 70 80 90 95 100"; suffix=jpg ;;
    jpeg2000)     default="200 100 64 48 32 24 16 12 8 6 4 3";  suffix=j2k ;;
    jpegxl)       default="15 10 8 6 4 3 2 1.5 1 0.5 0.25 0.1";  suffix=jxl ;;
    *) echo "unknown codec: $codec" >&2; exit 1 ;;
esac

DATA=../datasets
PARAMS=${PARAMS:-$default}
IMAGES=${IMAGES:-"$DATA/imgs-pgm8/*.pgm $DATA/imgs-ppm/*.ppm"}
OUT=out/rd
mkdir -p "$OUT" "$(dirname "$csv")"

echo "file,q,bpp,psnr_db,enc_ms,dec_ms,enc_kb,dec_kb" > "$csv"

now_ns() {
    date +%s%N
}

# set_commands param input compressed decoded: fills the arrays enc and dec
set_commands() {
    case $codec in
        jpeg)     enc=(cjpeg -quality "$1" -optimize -outfile "$3" "$2") ;;
        jpeg444)  enc=(cjpeg -quality "$1" -optimize -sample 1x1 -outfile "$3" "$2") ;;
        jpeg2000) enc=(opj_compress -i "$2" -o "$3" -I -r "$1") ;;
        jpegxl)   enc=(cjxl "$2" "$3" -d "$1" --num_threads=1) ;;
    esac
    case $codec in
        jpeg|jpeg444) dec=(djpeg -pnm -outfile "$4" "$3") ;;
        jpeg2000)     dec=(opj_decompress -i "$3" -o "$4") ;;
        jpegxl)       dec=(djxl "$3" "$4" --num_threads=1) ;;
    esac
}

for f in $IMAGES; do
    name=$(basename "$f")
    ext=${name##*.}
    pixels=$(identify -format "%w %h" "$f" | awk '{ print $1 * $2 }')

    for p in $PARAMS; do
        set_commands "$p" "$f" "$OUT/c.$suffix" "$OUT/d.$ext"

        t0=$(now_ns)
        /usr/bin/time -f "%M" -o "$OUT/enc.mem" "${enc[@]}" > /dev/null 2>&1
        t1=$(now_ns)
        /usr/bin/time -f "%M" -o "$OUT/dec.mem" "${dec[@]}" > /dev/null 2>&1
        t2=$(now_ns)

        bytes=$(stat -c %s "$OUT/c.$suffix")
        bpp=$(awk -v b="$bytes" -v p="$pixels" 'BEGIN { printf "%.4f", b * 8 / p }')
        psnr=$(./img_psnr "$f" "$OUT/d.$ext" | awk '{ print $6 }')
        enc_ms=$(( (t1 - t0) / 1000000 ))
        dec_ms=$(( (t2 - t1) / 1000000 ))

        echo "$name,$p,$bpp,$psnr,$enc_ms,$dec_ms,$(< "$OUT/enc.mem"),$(< "$OUT/dec.mem")" >> "$csv"
    done
    echo "  $name" >&2
done
echo "written: $csv" >&2