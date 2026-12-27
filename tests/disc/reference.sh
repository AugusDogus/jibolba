#!/bin/bash
# reference.sh [levels | tapes]: what the port reads from the disc, in the order of the reference (reference/README.md).
#   levels  the start of the engine and the loading of six levels: every operation of disc and auxiliary memory is equal, and so is every byte of the sounds (5 s)
#   tapes   the nine tapes from the start of the game, with voices that make no sound: the files, the music and the streams of speech each in their order.
#           One side may have more speech at the end of a tape. (10 s) With the sanitizers most tapes stop where a voice follows a freed object.
# Environment: BUILD (default build/native/san, for the tapes build/native/opt), REF, TAK2_ISO, JOBS as for tools/check. Exit code 0: equal.
set -u
cd "$(dirname "$0")/../.." || exit 1
B=${BUILD:-build/native/$([ "${1:-}" = tapes ] && echo opt || echo san)}; REF=${REF:-$PWD/../../../reference}; [ -d "$REF/runs" ] || REF=$HOME/.cache/jibolba/reference
[ -d "$REF/runs" ] || { echo "no reference in $REF: reference/README.md says how to make it"; exit 1; }
ISO=${TAK2_ISO:-$REF/bin/game.iso}; O=$B/disc; mkdir -p "$O"; export B REF ISO O
level() {
    local out rc=0; out=$("$B/disc_run" "$ISO" --level "$1" "$O/$1.tsv" "$REF/runs/$1/dumps/loaded_$1.aram" 2>&1) || rc=1
    out+=$'\n'$(tests/disc/compare_files.py "$O/$1.tsv" "$REF/runs/$1" --level) || rc=1
    [ $rc = 0 ] && echo "good $1: $(grep bytes <<< "$out")" || { echo "BAD  $1"; tail -8 <<< "$out" | cut -c1-240; }
}
tape() {        # NAME LAST_RETRACE [LEVEL]
    local o=$O/tape.$1 out rc=0; mkdir -p "$o"
    "$B/stream_run" "$ISO" "$REF/tapes/$1.t2rec" "$2" "$o" ${3:+--goto "$3" 1500} > "$o/log" 2>&1 || { rc=1; tail -3 "$o/log" | cut -c1-240; }
    out=$(tests/disc/compare_files.py "$o/files.tsv" "$REF/runs/$1" --apart) || rc=1
    [ $rc = 0 ] && echo "good tape $1" || { echo "BAD  tape $1"; echo "$out"; }
}
export -f level tape
case ${1:-levels} in
    levels) printf '%s\n' ST1D1 ST1N1 ST1RR2 ST2RAA ST2MJINT DRMFORT | xargs -P "${JOBS:-6}" -I{} bash -c 'level {}';;
    tapes) printf '%s\n' "boot 1600" "menu 3400" "newgame 6000" "ST1D1 6000 ST1D1" "ST1N1 6000 ST1N1" "ST1RR2 6000 ST1RR2" "ST2RAA 6000 ST2RAA" "ST2MJINT 8000 ST2MJINT" "DRMFORT 8000 DRMFORT" \
        | xargs -P "${JOBS:-6}" -I{} bash -c 'tape {}';;
    *) echo "reference.sh: levels or tapes, not $1"; exit 2;;
esac | tee "$O/result"
! grep -q BAD "$O/result"
