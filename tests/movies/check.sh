#!/bin/bash
# tests/movies/check.sh: the movies of the game. Exit code 0: all good. About 2 minutes with 6 jobs. tools/check movies builds the rest and calls it.
#   1. each of the 53 files from its first frame to its last: nothing damaged, every frame at its time, the sound in step and without holes
#   2. the first frames of each against the console's own library, main.dol in the interpreter of tests/functions: every pixel, every sample
#   3. the game with a tape: the logos and the movies that the title starts by itself; movies that are skipped and one from the menu; the levels that are movies.
#      Under the sanitizers with the decoder, and again with black pictures in place of it: that has to be the same run
#   4. without a decoder: no movie opens, and the title comes
# Environment: TAK2_ISO, JOBS (default 6), FRAMES of part 2 (default 24), BUILD (default build/native)
set -u
R=$(cd "$(dirname "$0")/../.." && pwd); cd "$R" || exit 1
ISO=${TAK2_ISO:-$R/orig/G2FE78/game.iso}; J=${JOBS:-6}; B=${BUILD:-build/native}; O=$R/build/native/movies; F=${FRAMES:-24}; bad=0
rm -rf "$O"; mkdir -p "$O"
cmake --build "$B/opt" -j "$J" --target movie_test > "$O/build.txt" 2>&1 || { grep -E 'error:|undefined' -A3 "$O/build.txt" | head -20; echo "movie_test was not built"; exit 1; }
export ISO O B F UBSAN_OPTIONS=print_stacktrace=0 ASAN_OPTIONS=detect_leaks=0

each() {    # NAME [OPTION...]: movie_test for each file
    local name=$1 n; shift
    "$B/opt/movie_test" "$ISO" --list | xargs -P "$J" -I{} bash -c 'm=$1; n=$2; shift 2; timeout 600 "$B/opt/movie_test" "$ISO" --only "$m" "$@" > "$O/$n.$m.txt" 2>&1 || { echo "BAD  $m: $(grep -v " faults$" "$O/$n.$m.txt" | head -2 | cut -c1-200)"; }' _ {} "$name" "$@" > "$O/$name.result"
    cat "$O/$name.result"; n=$(ls "$O/$name".*.txt | wc -l)
    echo "$name: $((n - $(grep -c BAD "$O/$name.result"))) of $n movies good"; [ "$n" = 53 ] && [ ! -s "$O/$name.result" ]
}
each play || bad=1
each console --console build/G2FE78/main.dol config/G2FE78/symbols.txt "$F" || bad=1

# NAME LAST "PRESSES" "MOVIES" [OPTION...]: MOVIES are the names in their order, with - behind those that end before their last frame.
run() {
    local n=$1 last=$2 k movies; tests/movies/press.py "$O/$n.t2rec" "$last" $3; mkdir -p "$O/$n/decoded" "$O/$n/blank"; movies=$4; shift 4
    timeout 600 "$B/san/tape_run" "$ISO" "$O/$n.t2rec" "$last" "$O/$n/decoded" --movies decoded "$@" > "$O/$n/decoded/log" 2>&1 & k=$!
    timeout 600 "$B/opt/tape_run" "$ISO" "$O/$n.t2rec" "$last" "$O/$n/blank" --movies blank "$@" > "$O/$n/blank/log" 2>&1 || { echo "BAD  $n: the run without the decoder failed: $(tail -1 "$O/$n/blank/log" | cut -c1-200)"; wait $k; return 1; }
    wait $k || { echo "BAD  $n: $(grep -m1 -E 'ERROR: Add|tape_run:|Retrace |Threads: ' "$O/$n/decoded/log" | cut -c1-200)"; return 1; }
    ! grep -m2 'runtime error:.*\(bink\|movie\)' "$O/$n/decoded/log" || return 1
    cmp -s "$O/$n/decoded/state.tsv" "$O/$n/blank/state.tsv" || { echo "BAD  $n: another run without the decoder, from retrace $(diff "$O/$n/decoded/state.tsv" "$O/$n/blank/state.tsv" | grep -m1 '^<' | cut -c3- | cut -f1) on"; return 1; }
    k=$(awk -F'\t' 'NR > 1 { sub(".*/", "", $3); sub(".bik", "", $3); printf "%s%s%s%s", s, $3, $4 < $5 ? "-" : "", $6 ? "(damaged)" : ""; s = " " }' "$O/$n/decoded/movies.tsv")
    [ "$k" = "$movies" ] || { echo "BAD  $n: the movies were \"$k\", not \"$movies\""; return 1; }
    echo "good $n: $k"
}
export -f run
card="520:DOWN 560:A"; skip="$card 700:A 760:START 820:B 900:X"
{
    printf 'run idle 12600 "%s" "thq nick avlogo BinkLogo Attract1 Attract2 Attract3 Attract4"\n' "$card"
    printf 'run skip 3000 "%s 1200:START 1360:A 1530:DOWN 1590:A 2100:START" "thq- nick- avlogo- BinkLogo- Tak2_Intro-"\n' "$skip"
    printf 'run extras 2700 "%s 1200:START 1320:DOWN 1400:A 1600:A 1800:A 2000:B 2200:DOWN 2300:A 2500:Y" "thq- nick- avlogo- BinkLogo- FOP_GCN- Jimmy_GBA-"\n' "$skip"
    # A story movie cannot be skipped at its place in the story; the button is pressed all the same.
    for l in "PNRift2 1500" "PNRift3 1500" "Wake 2500" "Giant 6000" "MnWhile2 6000"; do printf 'run %s %s "100:A 300:START" "%s" --level %s\n' $l ${l% *} ${l% *}; done
    printf 'run Tak2_End 11800 "100:A" "Tak2_End Tak2GCcredits" --level Tak2_End\n'
} | xargs -P $(((J + 1) / 2)) -d '\n' -I{} bash -c '{}' > "$O/runs.result"
sort "$O/runs.result"; [ "$(grep -c ^good "$O/runs.result")" = 9 ] || bad=1

mkdir -p "$O/none"; tests/movies/press.py "$O/none.t2rec" 1200 $card
"$B/opt/tape_run" "$ISO" "$O/none.t2rec" 1200 "$O/none" --movies skipped > "$O/none/log" 2>&1 && [ "$(wc -l < "$O/none/movies.tsv")" = 1 ] && [ "$(tail -1 "$O/none/state.tsv" | cut -f8)" != - ] &&
    echo "good without a decoder" || { echo "BAD  without a decoder: $(tail -1 "$O/none/log" | cut -c1-200)"; bad=1; }
exit $bad
