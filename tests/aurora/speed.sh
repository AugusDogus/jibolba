#!/bin/bash
# speed.sh [LEVEL...]: how long the work for a picture takes in the heaviest places (default ST1D1 ST2RAA D_KrashKourse d_Vine), without a window and without waiting: milliseconds
# on the clock and of the processor, for each thread and all. The best of ROUNDS (3) runs counts, because other programs only make it slower.
# Environment: BUILD (default build/native/opt), ROUNDS, REF, TAK2_ISO, OPTIONS (more options of picture_run, such as --60).
set -u
R=$(cd "$(dirname "$0")/../.." && pwd); B=${BUILD:-$R/build/native/opt}; REF=${REF:-$HOME/.cache/jibolba/reference}; ISO=${TAK2_ISO:-$R/orig/G2FE78/game.iso}
D=$R/build/pictures; mkdir -p "$D/cache" "$D/speed"
unset DISPLAY WAYLAND_DISPLAY
[ $# -gt 0 ] || set -- ST1D1 ST2RAA D_KrashKourse d_Vine
for l in "$@"; do
    tape=ST1D1; [ -f "$REF/tapes/$l.t2rec" ] && tape=$l
    for ((i = 0; i < ${ROUNDS:-3}; i++)); do
        # shellcheck disable=SC2086
        "$B/picture_run" "$ISO" "$REF/tapes/$tape.t2rec" 3210 "$D/speed" --goto "$l" 1500 --size 960 720 --cache "$D/cache" --measure 1700-3200 ${OPTIONS:-} 2>&1 | grep '^measured' || echo "$l: no result" >&2
    done | awk -v l="$l" -F'\t' '{ for (i = 4; i <= NF; i++) if ($i ~ /^all /) { split($i, a, " "); if (!n++ || a[2] < best) { best = a[2]; sub(/\tclock.*/, ""); sub(/^measured/, l); line = $0 } } } END { print line; exit !n }' || exit 1
done
