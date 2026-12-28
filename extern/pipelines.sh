#!/bin/bash
# extern/pipelines.sh [OUT]: plays the menus and all levels, without a window, and makes extern/pipelines.txt anew from the pipelines that they needed (pipelines.py).
# Needed when Aurora gets another version of its pipelines (the build says so), or when the game draws something in a new way. "pipelines.sh --missing [OUT]" plays with
# other input and only says what the list lacks; "pipelines.py add" puts it there. 5 to 20 minutes. Needs a graphics card, the disc image (TAK2_ISO) and the reference's
# tapes (REF). Both also play the ways through the story and the levels that "tools/check routes" has left in WAYS, half an hour more: a player gets to see what no input
# by chance reaches, and that is where the list had gaps. WAYS=none for none of them.
#   BUILD: default build/native/opt. JOBS: default 6. WAYS: default build/native/levels/routes. OUT: default build/pipelines; what is there from a run that was stopped is used again.
set -eu
R=$(cd "$(dirname "$0")/.." && pwd); seed=2; [ "${1:-}" != --missing ] || { seed=3; shift; }
export OUT=${1:-$R/build/pipelines}/$seed ISO=${TAK2_ISO:-$R/orig/G2FE78/game.iso}; T=${REF:-$HOME/.cache/jibolba/reference}/tapes
mkdir -p "$OUT/program"; OUT=$(cd "$OUT" && pwd)
cp "$R/${BUILD:-build/native/opt}/picture_run" "$OUT/program/"       # a folder without the list, or each run would have all of it
for kind in menus pause ride; do (cd "$R/tests/aurora" && python3 -c 'import sys, tapes; tapes.make(*sys.argv[1:])' $kind-$seed "$T/ST1D1.t2rec" "$OUT/$kind.t2rec"); done
play() {        # NAME TAPE LAST [options]
    local d=$OUT/runs/$1 tape=$2 last=$3; shift 3
    [ ! -e "$d/done" ] || return 0
    rm -rf "$d"; mkdir -p "$d/cache"
    if timeout 7200 "$OUT/program/picture_run" "$ISO" "$tape" "$last" "$d" --cache "$d/cache" --60 --look full "$@" > "$d/log" 2>&1; then touch "$d/done"; else echo "$d did not come to its end:"; tail -2 "$d/log"; return 1; fi
}
export -f play
# The first five give the order in which a new player needs them; pipelines.py counts what the others have.
{
    echo "01_boot $T/boot.t2rec 1500 --movies decoded"
    echo "02_menu $T/menu.t2rec 3400"
    echo "03_newgame $T/newgame.t2rec 3000"
    echo "04_first $T/ST1D1.t2rec 3700 --goto ST1D1 1500"
    echo "05_menus $OUT/menus.t2rec 4900"
    for level in ST1D1 ST2RAA; do echo "pause_$level $OUT/pause.t2rec 4900 --goto $level 1500"; done
    while read -r level; do
        [ $seed != 2 ] || echo "a_$level $T/ST1D1.t2rec 3700 --goto $level 1500"
        echo "b_$level $OUT/ride.t2rec 4900 --goto $level 1500 --aspect 16:9"
    done < <(tr -s ' ' '\n' < "$R/tests/levels/levels.txt")
    for way in "${WAYS:-$R/build/native/levels/routes}"/*/way.t2rec; do
        [ -f "$way" ] || continue
        d=$(dirname "$way"); name=$(basename "$d"); card=$OUT/$name.raw; rm -f "$card"      # as tests/routes/check.sh started them
        [ "$name" != load ] || cp "$d/../save/card.raw" "$card"
        level=; [ ! -f "$R/tests/routes/levels/$name.txt" ] || level=" --level $name"
        echo "way_$name $way $(tail -1 "$d/state.tsv" | cut -f1) --movies decoded --card $card$level"
    done
} | xargs -P "${JOBS:-6}" -L1 bash -c 'play "$@"' _ || echo "pipelines.sh: some runs failed; what they drew until then counts"
if [ $seed = 2 ]; then python3 "$R/extern/pipelines.py" collect "$OUT"/runs/*/cache; else python3 "$R/extern/pipelines.py" missing "$OUT"/runs/*/cache; fi
