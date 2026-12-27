#!/bin/bash
# tests/state/check.sh [TAPE...]: compares the memory of the game with the reference, member by member (README.md here), on the tapes of six levels.
# Exit code 0: every difference has a name in known_differences.txt. Needs tak2 with its console compiler, and the reference (reference/README.md).
#   REF        the reference, default $HOME/.cache/jibolba/reference. Its runs in unfused/ are used, which round as the port does
#   MOMENTS    the images, default "loaded update f2000 f3000": at the end of loading, at the first picture, and at these retraces
#   JOBS       at the same time, default 6; TAK2_DIR, TAK2_ISO as in tools/check
# build/state/prodg    the debug information of the console compiler, made again when the source of the game changes (30 s to 2 minutes)
# build/state/table.txt    what layouts.py makes of it
# build/state/TAPE     log, script.tsv, and a .tsv with every difference for each image
set -u
R=$(cd "$(dirname "$0")/../.." && pwd); cd "$R" || exit 2
T=${TAK2_DIR:-}; [ -n "$T" ] || { [ -d extern/tak2/src/game ] && T=$R/extern/tak2 || T=$(cd .. && pwd)/tak2; }
REF=${REF:-$HOME/.cache/jibolba/reference}/unfused; ISO=${TAK2_ISO:-$T/orig/G2FE78/game.iso}; S=$R/build/state; B=$R/build/native/san_logged; J=${JOBS:-6}
[ -d "$REF/runs" ] || { echo "no reference in $REF: make it with reference/build.sh, reference/run.sh and reference/unfused.sh, or set REF"; exit 2; }
all=; [ $# -gt 0 ] || [ -n "${MOMENTS:-}" ] || all=1
export R T REF ISO S B MOMENTS="${MOMENTS:-loaded update f2000 f3000}"
mkdir -p "$S/prodg"
[ $# -gt 0 ] || set -- ST1D1 ST1N1 ST1RR2 ST2RAA ST2MJINT DRMFORT
{ cmake -S . -B "$B" -G Ninja -DJIBOLBA_SANITIZE=ON -DTAK2_DIR="$T" && cmake --build "$B" --target state_run -j "$J"; } > "$S/build.txt" 2>&1 ||
    { grep -E 'CMake Error|hooks.py|error:|undefined' -A3 "$S/build.txt" | head -20; echo "the build failed, all of it is in $S/build.txt"; exit 2; }

prodg() {       # UNIT: the compiler may need longer than the time that prodg_cc.py gives it on a busy computer
    cd "$T" && python3 -c 'import sys; sys.path.insert(0, "tools"); import prodg_cc; prodg_cc.TIMEOUT_SECONDS = 900; sys.exit(prodg_cc.main())' --dir build/compilers/ProDG/3.9.3 --wrapper build/tools/wibo \
        -o "$S/prodg/$1.o" -- -O2 -gdwarf-2 -ffast-math -fno-weak -I include -I src -I build/G2FE78/include -DBUILD_VERSION=0 -DVERSION_G2FE78 "src/game/units/$1.cpp" > "$S/prodg/$1.log" 2>&1 || { echo "ProDG failed on $1:"; tail -5 "$S/prodg/$1.log"; return 1; }
}
one() {         # TAPE
    local t=$1 m a=() o=$S/$1 rc level; mkdir -p "$o"; rm -f "$o"/*.tsv
    level=$(awk -F'\t' '$2 == "loaded" { l = $3 } END { print l }' "$REF/runs/$t/events.tsv")
    for m in $MOMENTS; do case $t/$m in ST1RR2/f3000) ;; */f*) a+=("$m");; *) a+=("${m}_$level");; esac; done      # ST1RR2: another course by then, until AvatarModeRoam begins without a surface (surface = 0xFF, not 0)
    # twice: the first run finds the memory that nobody has written
    timeout 900 "$B/state_run" "$ISO" "$REF" "$t" "$S/table.txt" "$o" --unset "${a[@]}" > "$o/log" 2>&1 &&
        timeout 900 "$B/state_run" "$ISO" "$REF" "$t" "$S/table.txt" "$o" "${a[@]}" > "$o/log" 2>&1; rc=$?
    { [ $rc = 0 ] && echo "good $t" || echo "BAD  $t: exit $rc"; grep -aE '^(ST|DRM|boot|menu|newgame)[A-Za-z0-9]*/|^state_run:|^[0-9]+ (members|enemies)|^  .* times: ' "$o/log" | cut -c1-300 | head -${SHOW:-50}
      grep -a -A6 -m1 'ERROR: AddressSanitizer' "$o/log" | grep -aE 'ERROR|#[0-9] ' | sed 's/0x[0-9a-f]*//g; s# /[^ ]*/tak2/# #' | cut -c1-200; } > "$o/result"
    return $rc
}
export -f prodg one
export UBSAN_OPTIONS=print_stacktrace=0 ASAN_OPTIONS=detect_leaks=0:check_initialization_order=0:halt_on_error=0:fast_unwind_on_fatal=1

now=$(cd "$T" && find include src/game -type f \( -name '*.h' -o -name '*.cpp' \) -print0 | sort -z | xargs -0 cat | sha1sum | cut -d' ' -f1)
if [ "$(cat "$S/prodg/made_from" 2>/dev/null)" != "$now" ]; then
    rm -f "$S/prodg/made_from"
    (cd "$T/src/game/units" && ls *.cpp) | sed 's/\.cpp$//' | xargs -P "$J" -I{} bash -c 'prodg {}' || exit 2
    echo "$now" > "$S/prodg/made_from"
fi
if [ ! "$S/table.txt" -nt "$B/state_run" ] || [ ! "$S/table.txt" -nt "$S/prodg/made_from" ] || [ ! "$S/table.txt" -nt tests/state/layouts.py ]; then
    python3 tests/state/layouts.py "$S/prodg" "$B/state_run" "$T" "$S/table.txt" || exit 2
fi
printf '%s\n' "$@" | xargs -P "$J" -I{} bash -c 'one {}'; rc=$?
for t in "$@"; do cat "$S/$t/result"; done
if [ -n "$all" ] && [ $rc = 0 ]; then
    for t in "$@"; do grep -a '^  named' "$S/$t/log"; done | cut -f4 | sort -u > "$S/used"
    awk -F'\t' 'FNR == NR { used[$1] = 1; next } !/^#/ && NF && !(FNR in used) { print "not needed in this run: " $1 " (" $3 "): " $4 }' "$S/used" tests/state/known_differences.txt
fi
exit $((rc != 0))
