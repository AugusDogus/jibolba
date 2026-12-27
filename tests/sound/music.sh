#!/bin/bash
# music.sh: the music of the nine tapes, sample by sample against the reference (reference/README.md). 15 s without the build; the first time on a computer 1 to
# 2 minutes more, in which the reference plays the tapes without music: what is missing then is the music.
# ST1RR2 is compared up to retrace 3767, where the run leaves that of the reference.
# Environment: BUILD (default build/native/opt), REF, TAK2_ISO, JOBS as for tools/check, VOICES (default ~/.cache/jibolba/sound/voices). Exit code 0: equal.
set -u
cd "$(dirname "$0")/../.." || exit 1
B=${BUILD:-build/native/opt}; REF=$(realpath "${REF:-$HOME/.cache/jibolba/reference}"); V=${VOICES:-$HOME/.cache/jibolba/sound/voices}; J=${JOBS:-6}
[ -d "$REF/unfused/runs" ] || { echo "no reference in $REF: reference/README.md says how to make it"; exit 1; }
ISO=${TAK2_ISO:-$REF/bin/game.iso}; O=$B/sound; mkdir -p "$O"; export B REF ISO O V
cmake --build "$B" --target script_run -j "$J" > "$O/build.log" 2>&1 || { grep -E 'error:|undefined' -A3 "$O/build.log" | head -20; echo "the build failed, all of it is in $O/build.log"; exit 1; }
if [ ! -d "$V" ]; then
    mkdir -p "$(dirname "$V")"; new=$(mktemp -d "$V.XXXXXX")
    TAK2_NODTK=1 TAK2_ROUNDING=unfused "$REF/tools/run.sh" -n "$J" -o "$new" > "$O/voices.log" 2>&1 || { tail -5 "$O/voices.log"; exit 1; }
    rm -rf "$new"/*/dumps; mv -T "$new" "$V" 2> /dev/null || rm -rf "$new"      # somebody else was faster
fi
tape() {
    local o=$O/$1 r=$REF/unfused/runs/$1 out rc=0; mkdir -p "$o"
    cmp -s "$V/$1/state.tsv" "$r/state.tsv" || { echo "BAD  music $1: $V/$1 belongs to another reference. Delete $V, it is made anew."; return; }
    timeout 300 "$B/script_run" "$ISO" "$REF/unfused" "$1" "$o" --music > "$o/log" 2>&1 || { echo "BAD  music $1: $(tail -1 "$o/log" | cut -c1-240)"; return; }
    out=$(tests/sound/compare_music.py "$o/sound.wav" "$r/sound.wav" "$V/$1/sound.wav" $([ "$1" != ST1RR2 ] || echo 3767)) || rc=1
    [ $rc = 0 ] && echo "good music $1: $out" || echo "BAD  music $1: $out"
}
export -f tape
ls "$REF/unfused/runs" | xargs -P "$J" -I{} bash -c 'tape {}' | tee "$O/result"
[ -s "$O/result" ] && ! grep -q BAD "$O/result"
