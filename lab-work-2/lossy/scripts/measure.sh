# Shared by rd_curve.sh and rd_reference.sh (read with 'source', not run).
#
# measure command...: runs the command REPEAT times (default 1) and sets
#   ms  time of the fastest run, in ms: other programs can only make a run
#       slower, so the fastest one is the least disturbed
#   kb  peak memory, in KB
# The standard output of the command goes to $OUT/log.
REPEAT=${REPEAT:-1}

measure() {
    local i t0 t1 us best=""
    for ((i = 0; i < REPEAT; i++)); do
        # GNU time only has a resolution of 10 ms, so it gives just the memory.
        t0=$(date +%s%N)
        /usr/bin/time -f "%M" -o "$OUT/mem" "$@" > "$OUT/log" 2> /dev/null
        t1=$(date +%s%N)
        us=$(( (t1 - t0) / 1000 ))
        if [[ -z $best ]] || ((us < best)); then
            best=$us
        fi
    done
    ms=$(printf '%d.%03d' $((best / 1000)) $((best % 1000)))
    kb=$(< "$OUT/mem")
}
