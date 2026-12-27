#!/bin/bash
# run.sh [-l] [-s] [TAPE...]: plays the tapes of the reference in the native port and compares what the scripts did, call by call, with the reference.
#   -l   only the last level of each tape, started directly (script_run --level). Without it the whole tape from the first retrace on
#   -s   the build with the sanitizers instead of the fast one
# One line for each tape; the full comparison with the first difference is in build/native/scripts/TAPE.whole.txt or TAPE.level.txt.
# tests/scripts/reached.txt says how many calls were equal before. Ends with 1 if a tape gets less far than that, or stops with an error.
# Milestone 1 also wants the first 2,000 calls of each of the six levels to be equal, counted from the loading of the level: fewer are BAD.
#   ACCEPT=1   writes the numbers of this run into reached.txt
# Environment: REF (the reference, see reference/README.md; its runs in unfused/ are used, which round as the port does), TAK2_DIR, TAK2_ISO, JOBS (default 6).
set -uo pipefail
R=$(cd "$(dirname "$0")/../.." && pwd); cd "$R" || exit 1
export REF=${REF:-$HOME/.cache/jibolba/reference}/unfused MODE=whole ISO; V=opt J=${JOBS:-6}
while getopts "ls" o; do case $o in l) MODE=level;; s) V=san_logged;; *) exit 2;; esac; done; shift $((OPTIND - 1))
T=${TAK2_DIR:-}; [ -n "$T" ] || { [ -d extern/tak2/src/game ] && T=$R/extern/tak2 || T=$(cd .. && pwd)/tak2; }
ISO=${TAK2_ISO:-$T/orig/G2FE78/game.iso}
[ -r "$ISO" ] || { echo "no disc image at $ISO: set TAK2_ISO to your own image"; exit 1; }
[ -d "$REF/runs" ] || { echo "no reference in $REF: make it with reference/build.sh, reference/run.sh and reference/unfused.sh, or set REF"; exit 1; }
[ $# -gt 0 ] || { [ $MODE = level ] && set -- ST1D1 ST1N1 ST1RR2 ST2RAA ST2MJINT DRMFORT || set -- $(ls "$REF/runs"); }
export OUT=$R/build/native/scripts RUN=$R/build/native/$V/script_run ASAN_OPTIONS=detect_leaks=0:check_initialization_order=0 UBSAN_OPTIONS=print_stacktrace=0; mkdir -p "$OUT"
on=OFF; [ $V = opt ] || on=ON      # a folder of its own: tools/check looks at all units in build/native/san
{ cmake -S . -B build/native/$V -G Ninja -DJIBOLBA_SANITIZE=$on -DTAK2_DIR="$T" && cmake --build build/native/$V --target script_run -j "$J"; } > "$OUT/build.txt" 2>&1 ||
    { grep -E 'CMake Error|hooks.py|error:|undefined' -A3 "$OUT/build.txt" | head -20; echo "the build failed, all of it is in $OUT/build.txt"; exit 1; }

one() {
    local t=$1 d=$OUT/$1.$MODE rc known calls bad= how=(); mkdir -p "$d"
    [ $MODE = whole ] || how=(--from archive --states-from update --handles)
    timeout ${LIMIT:-120} "$RUN" "$ISO" "$REF" "$t" "$d" $([ $MODE = whole ] || echo --level) > "$d/log" 2>&1; rc=$?
    tests/scripts/compare.py "$REF/runs/$t" "$d" "${how[@]}" > "$d.txt" 2>&1
    calls=$(grep -oE '[0-9]+ calls equal' "$d.txt" | cut -d' ' -f1); calls=${calls:-0}
    known=$(awk -v t="$t" -v m=$MODE '$1 == t && $2 == m { print $3 }' tests/scripts/reached.txt)
    [ $rc = 0 ] || bad=" BAD: exit $rc, $(grep -m1 -E 'ERROR: Add|stopped at|script_run:|Retrace' "$d/log" | cut -c1-160)"
    [ "$calls" -ge "${known:-0}" ] || bad="$bad BAD: $known were equal before"
    # The calls from the loading of the level on, and all that the reference has: a level may have fewer than 2,000
    local need=0 own=$calls; case $t in ST*|DRM*) need=2000;; esac
    [ $MODE = level ] || { own=$(sed -nE 's/^([0-9]+) of them in the last level, .*/\1/p' "$d.txt"); grep -qxE "[0-9]+ of them in the last level, $t" "$d.txt" || own=0; }
    [ "${own:-0}" -ge $need ] || bad="$bad BAD: only the first ${own:-0} calls of the level are equal, not $need"
    echo "$t $MODE $calls" > "$d.reached"
    printf '%-9s %6d calls equal; %s%s\n' "$t" "$calls" "$(sed -n 's/^first difference in //p' "$d.txt" | cut -c1-150 | grep . || echo 'no difference')" "$bad"
    [ -z "$bad" ]
}
export -f one
printf '%s\n' "$@" | xargs -P "$J" -I{} bash -c 'one {}'; rc=$?
if [ "${ACCEPT:-}" = 1 ]; then
    { grep '^#' tests/scripts/reached.txt
      { for t in "$@"; do cat "$OUT/$t.$MODE.reached"; done; grep -v '^#' tests/scripts/reached.txt || true; } | awk '!seen[$1 " " $2]++' | sort -k2,2 -k1,1; } > "$OUT/reached.new" && mv "$OUT/reached.new" tests/scripts/reached.txt
fi
exit $((rc != 0))
