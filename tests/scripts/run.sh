#!/bin/bash
# run.sh [-l] [-s] [TAPE...]: plays the tapes of the reference in the native port and compares what the scripts did, call by call, with the reference.
#   -l   only the last level of each tape, started directly (script_run --level). Without it the whole tape from the first retrace on
#   -s   the build with the sanitizers instead of the fast one
# One line for each tape; the full comparison with the first difference is in build/native/scripts/TAPE.whole.txt or TAPE.level.txt.
# tests/scripts/reached.txt says how many calls were equal before. Ends with 1 if a tape gets less far than that, or stops with an error.
# Milestone 1 also wants the first 2,000 calls of each of the six levels to be equal, counted from the loading of the level: fewer are BAD.
# ST1RR2 is compared a second time, with the reference that rounds as the port does, and has to reach the 2,000 there: from retrace 2301 on the console goes
# another way by rounding alone (head of round_twice.sh, which makes that reference). reached.txt has it as whole_rounded and level_rounded.
#   ACCEPT=1   writes the numbers of this run into reached.txt
# Environment: REF (the reference, see reference/README.md), ROUNDED (that second one, default ${REF}_rounded), TAK2_DIR, TAK2_ISO, JOBS (default 6).
set -uo pipefail
R=$(cd "$(dirname "$0")/../.." && pwd); cd "$R" || exit 1
export REF=${REF:-$HOME/.cache/jibolba/reference} MODE=whole ISO; export ROUNDED=${ROUNDED:-${REF}_rounded}; V=opt J=${JOBS:-6}
while getopts "ls" o; do case $o in l) MODE=level;; s) V=san_logged;; *) exit 2;; esac; done; shift $((OPTIND - 1))
T=${TAK2_DIR:-}; [ -n "$T" ] || { [ -d extern/tak2/src/game ] && T=$R/extern/tak2 || T=$(cd .. && pwd)/tak2; }
ISO=${TAK2_ISO:-$T/orig/G2FE78/game.iso}
[ -r "$ISO" ] || { echo "no disc image at $ISO: set TAK2_ISO to your own image"; exit 1; }
[ -d "$REF/runs" ] || { echo "no reference in $REF: make it with reference/build.sh and reference/run.sh, or set REF"; exit 1; }
[ $# -gt 0 ] || { [ $MODE = level ] && set -- ST1D1 ST1N1 ST1RR2 ST2RAA ST2MJINT DRMFORT || set -- $(ls "$REF/runs"); }
export OUT=$R/build/native/scripts RUN=$R/build/native/$V/script_run ASAN_OPTIONS=detect_leaks=0:check_initialization_order=0 UBSAN_OPTIONS=print_stacktrace=0; mkdir -p "$OUT"
on=OFF; [ $V = opt ] || on=ON      # a folder of its own: tools/check looks at all units in build/native/san
{ cmake -S . -B build/native/$V -G Ninja -DJIBOLBA_SANITIZE=$on -DTAK2_DIR="$T" && cmake --build build/native/$V --target script_run -j "$J"; } > "$OUT/build.txt" 2>&1 ||
    { grep -E 'CMake Error|hooks.py|error:|undefined' -A3 "$OUT/build.txt" | head -20; echo "the build failed, all of it is in $OUT/build.txt"; exit 1; }

# compared TAPE KIND REFERENCE_RUN NEED: compares the run in $OUT/TAPE.$MODE and prints one line; NEED calls of the last level have to be equal, and as many
# in all as reached.txt has for this tape and KIND
compared() {
    local t=$1 kind=$2 d=$OUT/$1.$MODE f=$OUT/$1.$2 need=$4 known calls own bad= how=()
    [ $MODE = whole ] || how=(--from archive --states-from update --handles)
    tests/scripts/compare.py "$3" "$d" "${how[@]}" > "$f.txt" 2>&1
    calls=$(grep -oE "[0-9]+ calls equal" "$f.txt" | cut -d" " -f1); calls=${calls:-0}
    known=$(awk -v t="$t" -v m=$kind '$1 == t && $2 == m { print $3 }' tests/scripts/reached.txt)
    [ "$calls" -ge "${known:-0}" ] || bad=" BAD: $known were equal before"
    # The calls from the loading of the level on, and all that the reference has: a level may have fewer than 2,000
    own=$calls
    [ $MODE = level ] || { own=$(sed -nE 's/^([0-9]+) of them in the last level, .*/\1/p' "$f.txt"); grep -qxE "[0-9]+ of them in the last level, $t" "$f.txt" || own=0; }
    [ "${own:-0}" -ge "$need" ] || bad="$bad BAD: only the first ${own:-0} calls of the level are equal, not $need"
    echo "$t $kind $calls" >> "$d.reached"
    printf '%-9s %6d calls equal%s; %s%s\n' "$t" "$calls" "$([ $kind = $MODE ] || echo " with the console rounding twice")" \
        "$(sed -n 's/^first difference in //p' "$f.txt" | cut -c1-150 | grep . || echo 'no difference')" "$bad"
    [ -z "$bad" ]
}
one() {
    local t=$1 d=$OUT/$1.$MODE rc good=0 need=0; mkdir -p "$d"; : > "$d.reached"
    timeout ${LIMIT:-120} "$RUN" "$ISO" "$REF" "$t" "$d" $([ $MODE = whole ] || echo --level) > "$d/log" 2>&1; rc=$?
    [ $rc = 0 ] || { good=1; echo "$t BAD: exit $rc, $(grep -m1 -E 'ERROR: Add|stopped at|script_run:|Retrace' "$d/log" | cut -c1-160)"; }
    case $t in ST*|DRM*) need=2000;; esac
    [ $t != ST1RR2 ] || need=0
    compared $t $MODE "$REF/runs/$t" $need || good=1
    if [ $t = ST1RR2 ]; then
        if [ "$(cat "$ROUNDED/made_from" 2>/dev/null)" = "$(cat reference/reference.patch tests/scripts/round_twice.patch | git hash-object --stdin)" ]; then
            compared $t ${MODE}_rounded "$ROUNDED/runs/$t" 2000 || good=1
        else
            echo "$t BAD: $ROUNDED is not there or belongs to another reference.patch: make it with tests/scripts/round_twice.sh"; good=1
        fi
    fi
    return $good
}
export -f compared one
printf '%s\n' "$@" | xargs -P "$J" -I{} bash -c 'one {}'; rc=$?
if [ "${ACCEPT:-}" = 1 ]; then
    { grep '^#' tests/scripts/reached.txt
      { for t in "$@"; do cat "$OUT/$t.$MODE.reached"; done; grep -v '^#' tests/scripts/reached.txt || true; } | awk '!seen[$1 " " $2]++' | sort -k2,2 -k1,1; } > "$OUT/reached.new" && mv "$OUT/reached.new" tests/scripts/reached.txt
fi
exit $((rc != 0))
