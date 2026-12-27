#!/bin/bash
# check.sh [LEVEL:RETRACE...]: Aurora of the native build without a window. Exit code 0: all good.
#   1. empty_picture: cleared pictures and a square, read back
#   2. for each place (default ST1D1:2000 ST1D1:4500 ST2RAA:3000 DRMFORT:4500 D_KrashKourse:2400) pictures recorded from the reference (once, into build/pictures), drawn by play_pictures and compared
# Environment: BUILD (default build/native/opt), PLACES=none for part 1 only, and that of record_pictures.sh.
set -u
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/../.." && pwd); B=${BUILD:-$R/build/native/opt}; D=$R/build/pictures; mkdir -p "$D/cache"; bad=0
unset DISPLAY WAYLAND_DISPLAY; export ASAN_OPTIONS=detect_leaks=0
timeout 100 "$B/empty_picture" "$D/cache" > "$D/empty.txt" 2>&1 || bad=1; tail -1 "$D/empty.txt"
[ $# -gt 0 ] || set -- ST1D1:2000 ST1D1:4500 ST2RAA:3000 DRMFORT:4500 D_KrashKourse:2400
[ "${PLACES:-}" = none ] && set --
for p in "$@"; do
    r=$D/${p/:/.}; mkdir -p "$r/drawn"
    [ -f "$r/pictures.gxr" ] || "$H/record_pictures.sh" "${p%:*}" "${p#*:}" 4 "$r" || { bad=1; continue; }
    rm -f "$r"/drawn/*; echo "$p"
    timeout 200 "$B/play_pictures" "$r/pictures.gxr" "$r/drawn" --size 960x720 --folder "$D/cache" --rounds 100 > "$r/play.txt" 2>&1 || { bad=1; tail -3 "$r/play.txt"; continue; }
    grep ' times ' "$r/play.txt"; python3 "$H/compare_pictures.py" "$r" "$r/drawn" || bad=1
done
exit $bad
