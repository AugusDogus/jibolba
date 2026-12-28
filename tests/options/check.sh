#!/bin/bash
# check.sh IMAGE OUT [BUILD]: plays the scripts of this folder through the Options menu (options_run.cpp) and compares every setting, then does it in the player's
# program (program.sh). Needs a graphics card, no window.
set -u
cd "$(dirname "$0")/../.." || exit 1
iso=$1 out=$2 b=${3:-build/native/san} a=0
mkdir -p "$out/pages" "$out/hints" "$out/few" || exit 1
play() {    # SCRIPT [options]
    timeout 1200 "$b/options_run" "$iso" "tests/options/$1.txt" "$out/$1" --cache "$out/$1" "${@:2}" > "$out/$1.txt" 2>&1; local rc=$?
    if [ $rc = 0 ] && ! grep -q 'runtime error:' "$out/$1.txt"; then echo "$1: $(tail -1 "$out/$1.txt")"; return 0; fi
    grep -m5 -E '^wrong|options_run:|ERROR: Add|runtime error:' "$out/$1.txt" | cut -c1-200; echo "$1: exit code $rc, all of it is in $out/$1.txt"; return 1
}
play pages || a=1
play hints || a=1
play few --only lighting,specular,occlusion,bloom,colour,sharpening || a=1
tests/options/program.sh "$b" "$iso" "$out/player" > "$out/player.txt" 2>&1 && echo "player: $(grep -c ^good "$out/player.txt") of 8 good" || { grep -E '^wrong|^BAD|^the ' "$out/player.txt"; a=1; }
exit $a
