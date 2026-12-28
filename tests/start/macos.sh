#!/bin/bash
# tests/start/macos.sh APP BUILD PROCESSOR: what a Mac can test without a disc image and a player: the program in the app starts and says what it needs, and the tests of
# threads, tasks, clocks, heap, maths, voices, sound queue, controllers, memory card and tapes, which lie in BUILD. PROCESSOR: arm64 or x86_64, which Apple's processors
# run through Rosetta. Exit code 0: all good. No window, no sound (tools/mac_quiet.sb).
#   cmake --build BUILD --target libc_test thread_test heap_test sound_test beat_test voice_test input_test card_test tape_test empty_picture
# The empty picture, which Metal draws, is told but does not count: a Mac without a screen may have no graphics card.
set -u
R=$(cd "$(dirname "$0")/../.." && pwd); [ $# = 3 ] || { sed -n '2,7s/^# //p' "$0"; exit 2; }
P=$1/Contents/MacOS/Jibolba B=$2 cpu=$3 D=$(mktemp -d) bad=0; trap 'rm -rf "$D"' EXIT
export HOME=$D/home SDL_AUDIO_DRIVER=dummy; mkdir "$HOME" "$D/card" "$D/tapes" "$D/pictures"; ulimit -c 0       # heap_test crashes on purpose
run() { sandbox-exec -f "$R/tools/mac_quiet.sb" arch "-$cpu" "$@" > "$D/out" 2>&1; }
result() {      # GOOD WHAT, with what the program has printed
    if [ "$1" = 0 ]; then echo "good $2"; else echo "BAD  $2:"; tail -20 "$D/out"; bad=1; fi
}

run "$P" --help && grep -q '^jibolba \[FILE\]' "$D/out"; result $? "--help"
run "$P" --folder "$D/player" --headless --until 30; [ $? = 1 ] && grep -q "needs your own disc image" "$D/player/jibolba.log"; result $? "no image: it ends and says what it needs"
[ -z "$(ls -A "$HOME")" ]; result $? "nothing is written into the home folder"
for t in "libc_test $R/tests/libc/sums.txt 200000" thread_test heap_test sound_test beat_test voice_test input_test "card_test $D/card" "tape_test $D/tapes"; do
    run "$B"/$t; result $? "${t%% *}, $(tail -1 "$D/out" | cut -c1-200)"
done
if run "$B/empty_picture" "$D/pictures"; then result 0 "empty_picture, $(tail -1 "$D/out")"; else echo "not counted: empty_picture"; tail -5 "$D/out"; fi
exit $bad
