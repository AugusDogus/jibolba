#!/bin/bash
# reference.sh make | check: saving and loading through the menus, in the port and in the console's program (the reference), with the same tapes and cards.
#   make    plays the tapes in the reference, in a headless compositor (reference/shots.sh), with cards of its own; about 40 minutes. The result is in $CARDS:
#           save_LEVEL  from the title into a level, played, saved into slot 1 of an empty card
#           own_LEVEL   loads that save, plays on, saves into slot 2
#           port_LEVEL  the same with the card that the port has written on the tape save_LEVEL: the console's program reads our saves
#   check   plays all of them in the port, twice with other values in new memory, 20 s: the same run in each retrace, and the same save at its end but for what
#           compare_saves.py allows
# Both round alike (TAK2_ROUNDING=unfused). Environment: CARDS (default ~/.cache/jibolba/cards), BUILD (default build/native/opt), REF, TAK2_ISO, JOBS
set -u
cd "$(dirname "$0")/../.." || exit 1
export BUILD=${BUILD:-build/native/opt} REF=${REF:-$HOME/.cache/jibolba/reference} CARDS=${CARDS:-$HOME/.cache/jibolba/cards} T=$HOME/.cache/jibolba/linux/build/port/t
export ISO=${TAK2_ISO:-$REF/bin/game.iso} O=$PWD/$BUILD/saves LOAD_LAST=3700 SAVE_LAST=4100; mkdir -p "$O" "$CARDS"
LEVELS=${LEVELS:-"ST1D1:2 ST1N1:3 ST1RR2:2 ST2RAA:4"}         # with the seed of the random input
# Not compared, though its save serves the other two: the runs part at 1471, before the save, because of enemies that begin with old memory on the console
export APART="save_ST2RAA"
SAVE_TAPE="700:START:4 800:A:4 3000:START:4 3070:DOWN:4 3100:DOWN:4 3140:A:4 3400:A:4 3490:UP:4 3550:A:4"
LOAD_TAPE="700:START:4 760:RIGHT:4 800:A:4 1080:A:4 random:5:1500:2300 2700:START:4 2770:DOWN:4 2800:DOWN:4 2840:A:4 3050:DOWN:4 3100:A:4 3190:UP:4 3250:A:4"

port() {        # CASE OUT [options]: plays a case in the port
    local c=$CARDS/$1 o=$2 warp=; local n=$1; shift 2; rm -rf "$o"; mkdir -p "$o"; cp "$c/start.raw" "$o/end.raw"; chmod u+w "$o/end.raw"
    [ "${n%%_*}" != save ] || warp="--goto ${n#*_} 1400"
    "$BUILD/tape_run" "$ISO" "$c/tape.t2rec" "$(cat "$c/last")" "$o" --card "$o/end.raw" $warp "$@" > "$o/log" 2>&1
}
reference() {   # CASE
    local c=$CARDS/$1 o=$CARDS/$1/run warp= rc=0; mkdir -p "$o"/{card,h,r}; cp "$c/start.raw" "$o/card/MemoryCardA.USA.raw"
    [ "${1%%_*}" != save ] || warp="--goto-level ${1#*_} 1400"
    (cd "$o" && BOXHOME=$o/h BOXRUN=$o/r TAK2_STATE_DIR=$o/h TAK2_ROUNDING=unfused TZ=UTC LC_ALL=C GS="-W 640 -H 480 -w 640 -h 480 -r 60" timeout "${LIMIT:-3000}" "$T/gs.sh" "$REF/bin/tak2" --dol "$REF/bin/main.dol" \
        --env "$REF/bin/env" --iso "$REF/bin/game.iso" --window --no-fmv --mute --fast --card --card-dir "$o/card" --ref-out "$o" --replay "$c/tape.t2rec" --frames "$(cat "$c/last")" $warp > "$o/log" 2>&1) || rc=$?
    mv "$o/card/MemoryCardA.USA.raw" "$c/end.raw"; mv "$o/state.tsv" "$c/state.tsv"
    echo "$1: $(($(wc -l < "$c/state.tsv") - 2)) retraces (code $rc; 139 comes from the end of its window)"; rm -rf "$o"
}
new_case() { rm -rf "$CARDS/$1"; mkdir -p "$CARDS/$1"; cp "$2" "$CARDS/$1/start.raw"; cp "$CARDS/$3.t2rec" "$CARDS/$1/tape.t2rec"; echo "$4" > "$CARDS/$1/last"; }
make_level() {
    local n=$1
    new_case "save_$n" "$CARDS/empty.raw" "save_$n" $SAVE_LAST; reference "save_$n"
    port "save_$n" "$O/save_$n" || { echo "the port does not play save_$n"; return 1; }
    new_case "own_$n" "$CARDS/save_$n/end.raw" load $LOAD_LAST; new_case "port_$n" "$O/save_$n/end.raw" load $LOAD_LAST
    reference "own_$n"; reference "port_$n"
}
check_case() {
    [[ " $APART " != *" $1 "* ]] || return 0
    local n=$1 c=$CARDS/$1 o=$O/$1 slot=Tak2b.sav out rc=0
    [ "${n%%_*}" != save ] || slot=Tak2a.sav
    port "$n" "$o" || { echo "BAD  $n: $(tail -1 "$o/log" | cut -c1-200)"; return; }
    cmp -s <(tail -n +2 "$c/state.tsv" | cut -f1-5,8-12) <(tail -n +2 "$o/state.tsv") || {
        echo "BAD  $n: another run from retrace $(diff <(tail -n +2 "$c/state.tsv" | cut -f1-5,8-12) <(tail -n +2 "$o/state.tsv") | grep -m1 '^<' | cut -c3- | cut -f1) on"; return; }
    port "$n" "$o.filled" --heap-fill 90 && cmp -s "$o/state.tsv" "$o.filled/state.tsv" || { echo "BAD  $n: another run with other values in new memory"; return; }
    out=$(python3 tests/saves/compare_saves.py "$c/end.raw" $slot "$o/end.raw" $slot --console --filled "$o.filled/end.raw" $slot) || rc=1
    [ $rc = 0 ] && echo "good $n: $(head -1 <<< "$out")" || { echo "BAD  $n: another save"; head -12 <<< "$out" | cut -c1-200; }
}
export -f port reference new_case make_level check_case
case ${1:-} in
    make)
        python3 tests/saves/make_tape.py "$CARDS/load.t2rec" $LOAD_LAST $LOAD_TAPE
        "$BUILD/card_test" --empty "$CARDS/empty.raw" || exit 1
        for l in $LEVELS; do python3 tests/saves/make_tape.py "$CARDS/save_${l%:*}.t2rec" $SAVE_LAST random:${l#*:}:1700:2500 $SAVE_TAPE; done
        for l in $LEVELS; do echo "${l%:*}"; done | xargs -P 2 -I{} bash -c 'make_level {}';;       # more of them at once use up the memory of the graphics card
    check)
        ls -d "$CARDS"/{save,own,port}_*/ > /dev/null 2>&1 || { echo "no cards of the reference in $CARDS: make them with tests/saves/reference.sh make"; exit 1; }
        ls -d "$CARDS"/{save,own,port}_*/ | xargs -n1 basename | xargs -P "${JOBS:-6}" -I{} bash -c 'check_case {}' | sort | tee "$O/result"
        grep -q good "$O/result" && ! grep -q BAD "$O/result";;
    *) echo "reference.sh: make or check"; exit 2;;
esac
