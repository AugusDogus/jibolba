#!/bin/bash
# record_pictures.sh LEVEL RETRACE COUNT OUT: plays the tape of LEVEL in the reference (without one of its own: the input of ST1D1 after a warp to LEVEL) and writes to OUT
#   pictures.gxr   COUNT pictures from about RETRACE on: the commands to the graphics chip and the memory they point to (format: play_pictures.cpp)
#   s%05d.png      what the reference drew for them, 960x720
# Then: play_pictures OUT/pictures.gxr DIR --size 960x720, and compare_pictures.py OUT DIR.
# The recorder is recorder.patch; it is linked from the finished objects of the reference, which stays as it is. Everything in OUT is data of the game: keep it out of repositories.
# Environment: REFERENCE (its folder, with port/, tools/, tapes/ and bin/), WORK (the patched program, default build/recorder).
set -euo pipefail
H=$(cd "$(dirname "$0")" && pwd); T=$(realpath "${REFERENCE:-$HOME/.cache/jibolba/reference}"); W=${WORK:-$H/../../build/recorder}
[ $# = 4 ] || { sed -n 2,7p "$0"; exit 2; }
L=$1 F=$2 C=$3; mkdir -p "$4" "$W/bin"; O=$(cd "$4" && pwd); W=$(cd "$W" && pwd); B=$T/port/build/port/rt S=$T/port/runtime/src
if [ ! -x "$W/bin/tak2" ] || [ "$H/recorder.patch" -nt "$W/bin/tak2" ] || [ "$T/bin/tak2" -nt "$W/bin/tak2" ]; then
    rm -rf "$W/runtime"; mkdir -p "$W/runtime/src"; cp "$S"/{main_aurora,gx_fifo}.cpp "$W/runtime/src/"
    patch -s -d "$W" -p1 < "$H/recorder.patch"
    all=$(ninja -C "$B" -t commands tak2_aot_new); cd "$B"; p=()
    for f in main_aurora gx_fifo; do
        c=$(grep -- "-c $S/$f.cpp" <<< "$all" | grep -E 'tak2_aot.dir|gcrt.dir' | head -1)
        bash -c "${c%% -MD*} -w -o '$W/$f.o' -c '$W/runtime/src/$f.cpp'" & p+=($!)
    done
    for x in "${p[@]}"; do wait "$x"; done
    c=$(grep -- '-o tak2_aot_new' <<< "$all"); d=CMakeFiles/tak2_aot.dir
    c=${c/-Xlinker --dependency-file=$d\/link.d/}; c=${c/$d\/src\/main_aurora.cpp.o/$W/main_aurora.o $W/gx_fifo.o}; c=${c/-o tak2_aot_new/-o $W/bin/tak2.new}
    bash -c "$c"
    for x in env game.iso main.dol natives.tsv; do ln -sfn "$T/bin/$x" "$W/bin/$x"; done
    mv "$W/bin/tak2.new" "$W/bin/tak2"
fi
tape=$L; [ -f "$T/tapes/$L.t2rec" ] || tape=ST1D1
if [ $tape = "$L" ]; then g=$(grep "^$L *|" "$T/tools/tapes.txt" | cut -d'|' -f4 | xargs); else g="$L 1500"; fi
rm -f "$O"/s?????.png "$O/pictures.gxr"
REF=$W TAK2_GXREC=$F:$C:$O/pictures.gxr "$T/tools/shots.sh" "$O" "$(seq -s, "$F" $((F + 2*C + 3)))" ${g:+--goto-level $g} --replay "$T/tapes/$tape.t2rec" --aniso 0 --msaa 1 --look off --frames $((F + 2*C + 60)) > /dev/null
n=$(grep -ac '\[gxrec\] picture' "$O/log" || true)
[ "$n" = "$C" ] || { echo "only $n of $C pictures were recorded, see $O/log"; exit 1; }
grep -a '\[gxrec\]' "$O/log" | tail -1
