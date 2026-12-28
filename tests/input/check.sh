#!/bin/bash
# tests/input/check.sh: controllers, keyboard and touch screen (src/shell/input*), without the real ones: the test runs where /dev/input is empty, with no display
# and no sound, on controllers that only exist in SDL.
#   1. Everything but the game, in both builds.
#   2. The game from its start through the menus, the way of the reference's tape "menu": the same presses on a controller, on the last of three, on the
#      keyboard, with the mouse and on the touch screen. Each has to be the reference's own run, and what the game got has to be the tape.
#   3. What the game got, played by tape_run, is this run again; also of a way through the menus with nothing but the pointer of the mouse.
#   4. A Dinky Game for two: the second controller moves the second player, is pulled out, which pauses the game, and put back, and shakes when the game wants it.
# Environment: TAK2_ISO, REF as in tools/check. Exit code 0: all good.
set -u
R=$(cd "$(dirname "$0")/../.." && pwd); cd "$R" || exit 1
ISO=${TAK2_ISO:-$R/orig/G2FE78/game.iso}; REF=${REF:-$HOME/.cache/jibolba/reference}; O=$R/build/native/levels/input; LAST=3400 TWO=5000
command -v bwrap > /dev/null || { echo "input: bwrap (bubblewrap) is missing; without it the test would open the controllers of this computer"; exit 1; }
box() { env -u DISPLAY -u WAYLAND_DISPLAY -u DBUS_SESSION_BUS_ADDRESS SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy timeout 300 bwrap --die-with-parent --dev-bind / / --tmpfs /dev/input -- "$@"; }
fail=0
for v in san opt; do
    mkdir -p "$O/$v"; box build/native/$v/input_test > "$O/$v/log" 2>&1 && ! grep -q 'runtime error:' "$O/$v/log" && echo "$v: $(tail -1 "$O/$v/log")" || { fail=1; echo "BAD  $v:"; head -20 "$O/$v/log" | cut -c1-240; }
done
tape=$REF/tapes/menu.t2rec state=$REF/runs/menu/state.tsv
[ -r "$tape" ] && [ -r "$state" ] || { echo "the runs of the game are left out: no reference in $REF"; exit $fail; }
two() {     # FILE: the second player walks from 1500 on, has no controller from 1560 to 1680, in a pause that START of the first ends at 1690, and then goes on; the first never moves by himself
    awk -F'\t' '{ lost[$1] = $2; number[$1] = $3; one[$1] = $4 " " $6; x[$1] = $8; at[$1] = $8 " " $10; paused[$1] = $12; shake1 += $7; shake2 += $11 }
        function off(a, b) { return a > b ? a - b : b - a }
        END { if (number[1500] != 2 || off(x[1560], x[1500]) < 1) why = "the second player does not walk"
            else if (one[1560] != one[1500]) why = "the first player moves"
            else if (lost[1559] != 0 || lost[1561] != 2 || lost[1679] != 2 || lost[1682] != 0) why = "the lost controller is not known"
            else if (paused[1559] || !paused[1580] || !paused[1689] || paused[1730]) why = "the game does not pause while the controller is away, or does not go on by START"
            else if (at[1600] != at[1680]) why = "the second player walks without a controller"
            else if (off(x[1730], x[1680]) < 1) why = "the second player does not go on"
            else if (shake1 != 0 || shake2 < 20 || shake2 > 40) why = "the motors run for " shake1 + 0 " and " shake2 + 0 " retraces"
            print why == "" ? "good two" : "BAD  two: " why; exit why != "" }' "$1"
}
again() {   # DEVICE
    local o=$O/$1; mkdir -p "$o/again"
    timeout 300 build/native/opt/tape_run "$ISO" "$o/tape.t2rec" $LAST "$o/again" > "$o/again/log" 2>&1 && cmp -s "$o/state.tsv" "$o/again/state.tsv" && echo "good $1 again" || { echo "BAD  $1 again: the tape is not the same run"; return 1; }
}
play() {    # DEVICE
    local o=$O/$1 last=$LAST; mkdir -p "$o"; [ "$1" != two ] || last=$TWO
    box build/native/opt/input_test "$ISO" "$tape" $last "$o" "$1" > "$o/log" 2>&1 && grep -q '^finished$' "$o/log" || { echo "BAD  $1: $(grep -m1 -E 'Threads:|cannot|ERROR|has left|^retrace|^this is|^a click' "$o/log" | cut -c1-200)"; return 1; }
    [ "$1" != two ] || { two "$o/players.tsv"; return; }
    [ "$1" != pointer ] || { again pointer; return; }
    cmp -s <(head -$((LAST + 1)) "$state" | cut -f1-5,8,9) <(head -$((LAST + 1)) "$o/state.tsv" | cut -f1-7) || { echo "BAD  $1: not the run of the reference"; return 1; }
    cmp -s <(tail -c +12 "$tape" | head -c $((18 * (LAST - 1)))) <(tail -c +12 "$o/tape.t2rec") || { echo "BAD  $1: the game got something else than the tape"; return 1; }
    echo "good $1"
}
pids=(); for d in controller third keyboard mouse pointer touch two; do play $d & pids+=($!); done; for p in "${pids[@]}"; do wait "$p" || fail=1; done
again controller || fail=1
exit $fail
