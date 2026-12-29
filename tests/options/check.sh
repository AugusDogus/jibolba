#!/bin/bash
# check.sh IMAGE OUT [BUILD]: plays the scripts of this folder through the Options menu (options_run.cpp) and compares every setting, then does it in the player's
# program (program.sh). Needs a graphics card, no window.
set -u
cd "$(dirname "$0")/../.." || exit 1
iso=$1 out=$2 b=${3:-build/native/san} a=0
mkdir -p "$out/pages" "$out/hints" "$out/controls" "$out/pointer" "$out/list" "$out/loaded" "$out/few" || exit 1
play() {    # SCRIPT [options]
    timeout 1200 "$b/options_run" "$iso" "tests/options/$1.txt" "$out/$1" --cache "$out/$1" "${@:2}" > "$out/$1.txt" 2>&1; local rc=$?
    if [ $rc = 0 ] && ! grep -q 'runtime error:' "$out/$1.txt"; then echo "$1: $(tail -1 "$out/$1.txt")"; return 0; fi
    grep -m5 -E '^wrong|options_run:|ERROR: Add|runtime error:' "$out/$1.txt" | cut -c1-200; echo "$1: exit code $rc, all of it is in $out/$1.txt"; return 1
}
new_card() { echo "$(mktemp -d "$out/pointer/card.XXXXXX")/card.raw"; }
play pages || a=1
play hints || a=1
play controls || a=1
# What the player reads does not change what happens: the same buttons with the hints for a keyboard and with those of the console
course() {  # NAME TAPE RETRACES LEVEL [options]
    mkdir -p "$out/$1" && timeout 1200 "$b/picture_run" "$iso" "$2" "$3" "$out/$1" --level "$4" --from "$3" --cache "$out/hints" "${@:5}" > "$out/$1.txt" 2>&1 || { tail -3 "$out/$1.txt"; return 1; }
}
same_course() {     # TAPE RETRACES LEVEL
    course as_console "$@" && course as_keyboard "$@" --keys --host-words && cmp "$out/as_console/state.tsv" "$out/as_keyboard/state.tsv" && echo "$3: the same course with other hints"
}
same_course "$out/hints/tape.t2rec" 3500 ST1RR1 || a=1
# the first level, where the player reads how to walk and then walks
mkdir -p "$out/first" && "$b/tape_run" "$iso" random:4 2400 "$out/first" --level ST1N1 --record "$out/first/tape.t2rec" > "$out/first.txt" 2>&1 && same_course "$out/first/tape.t2rec" 2400 ST1N1 || a=1
play pointer --card "$(new_card)" || a=1
play list --set main_menu=list --card "$(new_card)" || a=1
play loaded --card "$(new_card)" || a=1
play few --only lighting,specular,occlusion,bloom,colour,sharpening || a=1
tests/options/program.sh "$b" "$iso" "$out/player" > "$out/player.txt" 2>&1 && echo "player: $(grep -c ^good "$out/player.txt") of 9 good" || { grep -E '^wrong|^BAD|^the ' "$out/player.txt"; a=1; }
exit $a
