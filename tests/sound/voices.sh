#!/bin/bash
# voices.sh: everything that the nine tapes play, voices and music, tick by tick against the reference (reference/README.md), mixed as the reference mixes. 15 s without the build.
# tests/sound/known.txt says how far the sound is the same to the last bit, and why not further. The numbers may only get better.
# Environment: BUILD (default build/native/opt), REF, TAK2_ISO, JOBS as for tools/check. Exit code 0: as good as known.
set -u
cd "$(dirname "$0")/../.." || exit 1
B=${BUILD:-build/native/opt}; REF=$(realpath "${REF:-$HOME/.cache/jibolba/reference}")/unfused; J=${JOBS:-6}
[ -d "$REF/runs" ] || { echo "no reference in $REF: reference/README.md says how to make it"; exit 1; }
ISO=${TAK2_ISO:-$REF/bin/game.iso}; O=$B/sound; mkdir -p "$O"; export B REF ISO O
cmake --build "$B" --target script_run voice_test -j "$J" > "$O/build_voices.log" 2>&1 || { grep -E 'error:|undefined' -A3 "$O/build_voices.log" | head -20; echo "the build failed, all of it is in $O/build_voices.log"; exit 1; }
tape() {
    local o=$O/voices.$1 out rc=0; mkdir -p "$o"
    timeout 300 "$B/script_run" "$ISO" "$REF" "$1" "$o" --sound --as-reference > "$o/log" 2>&1 || { echo "BAD  voices $1: $(tail -1 "$o/log" | cut -c1-240)"; return; }
    out=$(tests/sound/compare_sound.py "$o/sound.wav" "$REF/runs/$1/sound.wav" "$2" "$3" 2>&1) || rc=1
    [ $rc = 0 ] && echo "good voices $1: $out" || echo "BAD  voices $1: $out; known are $2 and $3"
}
export -f tape
grep -v '^#' tests/sound/known.txt | xargs -P "$J" -L1 bash -c 'tape "$@"' _ | tee "$O/voices.result"
[ -s "$O/voices.result" ] && ! grep -q BAD "$O/voices.result"
