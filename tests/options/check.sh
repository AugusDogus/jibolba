#!/bin/bash
# check.sh IMAGE OUT [BUILD]: plays the scripts of this folder through the Options menu (options_run.cpp) and compares every setting. Needs a graphics card, no window.
set -u
cd "$(dirname "$0")/../.." || exit 1
iso=$1 out=$2 b=${3:-build/native/san} a=0
mkdir -p "$out/pages" "$out/few" || exit 1
play() {    # SCRIPT [options]
    timeout 300 "$b/options_run" "$iso" "tests/options/$1.txt" "$out/$1" --cache "$out/$1" "${@:2}" > "$out/$1.txt" 2>&1; local rc=$?
    if [ $rc = 0 ] && ! grep -q 'runtime error:' "$out/$1.txt"; then echo "$1: $(tail -1 "$out/$1.txt")"; return 0; fi
    grep -m5 -E '^wrong|options_run:|ERROR: Add|runtime error:' "$out/$1.txt" | cut -c1-200; echo "$1: exit code $rc, all of it is in $out/$1.txt"; return 1
}
play pages || a=1
play few --without fullscreen,aspect,resolution,framerate,msaa,anisotropy,show_fps,keyboard,movies,quit || a=1
exit $a
