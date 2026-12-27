#!/bin/bash
# reference.sh make | check: saving and loading through the menus, in the port and in the console's program (the reference), with the same tapes and cards.
#   make    plays the tapes in the reference, in a headless compositor (reference/shots.sh), with cards of its own; about 40 minutes. The result is in $CARDS:
#           save_LEVEL  from the title into a level, played, saved into slot 1 of an empty card
#           own_LEVEL   loads that save, plays on, saves into slot 2
#           port_LEVEL  the same with the card that the port has written on the tape save_LEVEL: the console's program reads our saves
#   check   plays all of them in the port, twice with other values in new memory (91 is odd, for the fields of one bit), 20 s: the same run in each retrace, and the same save at its end but for what
#           compare_saves.py allows
#           The runs of save_LEVEL begin with what the console's memory held for some enemies after the warp ($CARDS/save_LEVEL/old_memory, tests/scripts/old_memory.py;
#           made here if it is missing, a minute for each).
# Both round alike (TAK2_ROUNDING=unfused). Environment: CARDS (default ~/.cache/jibolba/cards), BUILD (default build/native/opt), REF, TAK2_ISO, JOBS
set -u
cd "$(dirname "$0")/../.." || exit 1
export BUILD=${BUILD:-build/native/opt} REF=${REF:-$HOME/.cache/jibolba/reference} CARDS=${CARDS:-$HOME/.cache/jibolba/cards} T=$HOME/.cache/jibolba/linux/build/port/t
export ISO=${TAK2_ISO:-$REF/bin/game.iso} O=$PWD/$BUILD/saves LOAD_LAST=3700 SAVE_LAST=4100; mkdir -p "$O" "$CARDS"
LEVELS=${LEVELS:-"ST1D1:2 ST1N1:3 ST1RR2:2 ST2RAA:4"}         # with the seed of the random input
WARP=1400; export WARP
SAVE_TAPE="700:START:4 800:A:4 3000:START:4 3070:DOWN:4 3100:DOWN:4 3140:A:4 3400:A:4 3490:UP:4 3550:A:4"
LOAD_TAPE="700:START:4 760:RIGHT:4 800:A:4 1080:A:4 random:5:1500:2300 2700:START:4 2770:DOWN:4 2800:DOWN:4 2840:A:4 3050:DOWN:4 3100:A:4 3190:UP:4 3250:A:4"

port() {        # CASE OUT [options]: plays a case in the port
    local c=$CARDS/$1 o=$2 n=$1 warp=(); shift 2; rm -rf "$o"; mkdir -p "$o"; cp "$c/start.raw" "$o/end.raw"; chmod u+w "$o/end.raw"
    [ "${n%%_*}" != save ] || warp=(--goto "${n#*_}" $WARP --old-memory "$(cat "$c/old_memory")")
    "$BUILD/tape_run_logged" "$ISO" "$c/tape.t2rec" "$(cat "$c/last")" "$o" --card "$o/end.raw" "${warp[@]}" "$@" > "$o/log" 2>&1
}
play() {        # CASE FOLDER LAST [options]: plays a case in the reference; its state.tsv, dumps and card stay in the folder
    local c=$CARDS/$1 o=$2 last=$3 warp= rc=0; mkdir -p "$o"/{card,h,r}; cp "$c/start.raw" "$o/card/MemoryCardA.USA.raw"
    [ "${1%%_*}" != save ] || warp="--goto-level ${1#*_} $WARP"
    shift 3
    (cd "$o" && BOXHOME=$o/h BOXRUN=$o/r TAK2_STATE_DIR=$o/h TAK2_ROUNDING=unfused TZ=UTC LC_ALL=C GS="-W 640 -H 480 -w 640 -h 480 -r 60" timeout "${LIMIT:-3000}" "$T/gs.sh" "$REF/bin/tak2" --dol "$REF/bin/main.dol" \
        --env "$REF/bin/env" --iso "$REF/bin/game.iso" --window --no-fmv --mute --fast --card --card-dir "$o/card" --ref-out "$o" --replay "$c/tape.t2rec" --frames "$last" $warp "$@" > "$o/log" 2>&1) || rc=$?
    echo $rc > "$o/code"
}
reference() {   # CASE
    local c=$CARDS/$1 o=$CARDS/$1/run rc; play "$1" "$o" "$(cat "$c/last")"; rc=$(cat "$o/code")
    mv "$o/card/MemoryCardA.USA.raw" "$c/end.raw"; mv "$o/state.tsv" "$c/state.tsv"
    echo "$1: $(($(wc -l < "$c/state.tsv") - 2)) retraces (code $rc; 139 comes from the end of its window)"; rm -rf "$o"
}
old_memory() {  # CASE: of a warp, once
    local c=$CARDS/$1 l=${1#*_} o; [ "${1%%_*}" = save ] && [ ! -e "$c/old_memory" ] || return 0
    o=$(mktemp -d "$c/loading.XXXXXX"); play "$1" "$o" $((WARP + 100)) --ref-dumps "loaded:$l"
    python3 tests/scripts/old_memory.py "$o/dumps/loaded_$l.mem" > "$o/old_memory" && mv "$o/old_memory" "$c/old_memory" || { echo "$1: the reference has not loaded the level, see $o/log"; return 1; }
    rm -rf "$o"
}
new_case() { rm -rf "$CARDS/$1"; mkdir -p "$CARDS/$1"; cp "$2" "$CARDS/$1/start.raw"; cp "$CARDS/$3.t2rec" "$CARDS/$1/tape.t2rec"; echo "$4" > "$CARDS/$1/last"; }
make_level() {
    local n=$1
    new_case "save_$n" "$CARDS/empty.raw" "save_$n" $SAVE_LAST; reference "save_$n"; old_memory "save_$n" || return 1
    port "save_$n" "$O/save_$n" || { echo "the port does not play save_$n"; return 1; }
    new_case "own_$n" "$CARDS/save_$n/end.raw" load $LOAD_LAST; new_case "port_$n" "$O/save_$n/end.raw" load $LOAD_LAST
    reference "own_$n"; reference "port_$n"
}
check_case() {
    local n=$1 c=$CARDS/$1 o=$O/$1 slot=Tak2b.sav out rc=0
    [ "${n%%_*}" != save ] || slot=Tak2a.sav
    port "$n" "$o" || { echo "BAD  $n: $(tail -1 "$o/log" | cut -c1-200)"; return; }
    cmp -s <(tail -n +2 "$c/state.tsv" | cut -f1-5,8-12) <(tail -n +2 "$o/state.tsv") || {
        echo "BAD  $n: another run from retrace $(diff <(tail -n +2 "$c/state.tsv" | cut -f1-5,8-12) <(tail -n +2 "$o/state.tsv") | grep -m1 '^<' | cut -c3- | cut -f1) on"; return; }
    port "$n" "$o.filled" --heap-fill 91 && cmp -s "$o/state.tsv" "$o.filled/state.tsv" || { echo "BAD  $n: another run with other values in new memory"; return; }
    out=$(python3 tests/saves/compare_saves.py "$c/end.raw" $slot "$o/end.raw" $slot --console --filled "$o.filled/end.raw" $slot) || rc=1
    [ $rc = 0 ] && echo "good $n: $(head -1 <<< "$out")" || { echo "BAD  $n: another save"; head -12 <<< "$out" | cut -c1-200; }
}
export -f port play reference old_memory new_case make_level check_case
build() {
    { cmake -S . -B "$BUILD" -G Ninja && cmake --build "$BUILD" -j "${JOBS:-6}" --target tape_run_logged card_test; } > "$O/build" 2>&1 || { grep -E 'CMake Error|hooks.py|error:|undefined' -A3 "$O/build" | head -20; echo "the build failed, all of it is in $O/build"; exit 1; }
}
case ${1:-} in
    make)
        build
        python3 tests/saves/make_tape.py "$CARDS/load.t2rec" $LOAD_LAST $LOAD_TAPE
        "$BUILD/card_test" --empty "$CARDS/empty.raw" || exit 1
        for l in $LEVELS; do python3 tests/saves/make_tape.py "$CARDS/save_${l%:*}.t2rec" $SAVE_LAST random:${l#*:}:1700:2500 $SAVE_TAPE; done
        for l in $LEVELS; do echo "${l%:*}"; done | xargs -P 2 -I{} bash -c 'make_level {}';;       # more of them at once use up the memory of the graphics card
    check)
        ls -d "$CARDS"/{save,own,port}_*/ > /dev/null 2>&1 || { echo "no cards of the reference in $CARDS: make them with tests/saves/reference.sh make"; exit 1; }
        build
        ls -d "$CARDS"/save_*/ | xargs -n1 basename | xargs -P 2 -I{} bash -c 'old_memory {}' || exit 1
        ls -d "$CARDS"/{save,own,port}_*/ | xargs -n1 basename | xargs -P "${JOBS:-6}" -I{} bash -c 'check_case {}' | sort | tee "$O/result"
        grep -q good "$O/result" && ! grep -q BAD "$O/result";;
    *) echo "reference.sh: make or check"; exit 2;;
esac
