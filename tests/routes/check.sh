#!/bin/bash
# check.sh OUT: plays the story from the start of the program to the end of the last file of tests/routes/story, with a new memory card in the slot, and looks at the
# goal of each line (route_run, build/native/opt). Then tape_run plays the same input under the sanitizers: they may find nothing, and it has to be the same run in
# every retrace. ROUTES: other files in place of these, in their order. TAPES=0 leaves out the sanitizers, BUILD=DIR is another build for the first part.
set -u
R=$(cd "$(dirname "$0")/../.." && pwd); cd "$R" || exit 1
o=${1:?usage: check.sh OUT}; mkdir -p "$o/san"; iso=${TAK2_ISO:-orig/G2FE78/game.iso}; rm -f "$o"/*.raw "$o"/state.tsv "$o"/san/*
read -ra routes <<< "${ROUTES:-$(echo tests/routes/story/*.txt)}"
"${BUILD:-build/native/opt}/route_run" "$iso" "${routes[@]}" --play --movies blank --card "$o/card.raw" --tape "$o/story.t2rec" --state "$o/state.tsv" > "$o/log" 2>&1
code=$?; end=$(tail -1 "$o/log")
grep -E '^[0-9]+: level ' "$o/log" | awk '{print $3 " from retrace " $1}' | tr -d : | paste -sd, | sed 's/,/, /g'
[ $code = 0 ] || { echo "BAD  the story: $(grep -E 'NOT REACHED|route_run:' "$o/log" | tail -1 | cut -c1-200)"; echo "     $end"; exit 1; }
[ "${TAPES:-1}" = 1 ] || { echo "story: good, $end"; exit 0; }
last=$(tail -1 "$o/state.tsv" | cut -f1)
build/native/san/tape_run "$iso" "$o/story.t2rec" "$last" "$o/san" --movies blank --card "$o/san/card.raw" > "$o/san/log" 2>&1 && grep -q '^finished$' "$o/san/log" && ! grep -q 'runtime error:' "$o/san/log" ||
    { echo "BAD  the story under the sanitizers: $(grep -m3 -hE 'ERROR: Add|runtime error:|^tape_run:' "$o/san/log" | cut -c1-200 | tr '\n' ';')"; exit 1; }
cmp "$o/state.tsv" <(head -$((last + 1)) "$o/san/state.tsv") || { echo "BAD  the run under the sanitizers is another one"; exit 1; }
echo "story: good, the same run under the sanitizers, $end"
