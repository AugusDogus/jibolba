#!/bin/bash
# check.sh OUT: plays the story from the start of the program to the end of the last file of tests/routes/story, with a new memory card in the slot, and looks at the
# goal of each line (route_run, build/native/opt). Then tape_run plays the same input under the sanitizers: they may find nothing, and it has to be the same run in
# every retrace. The same for each file of tests/routes/levels, a later level that the story does not reach yet: LEVEL.txt starts at the entry of LEVEL.
# ROUTES: only these files of the story, in their order; "none" for none. LEVELS: only these levels. TAPES=0 leaves out the sanitizers, BUILD=DIR is another build
# for the first part. Beside them a game is saved in ST1D1 (tests/routes/saving), and another run loads it from the title; SAVING=0 leaves that out.
set -u
R=$(cd "$(dirname "$0")/../.." && pwd); cd "$R" || exit 1
out=${1:?usage: check.sh OUT}; iso=${TAK2_ISO:-orig/G2FE78/game.iso}

# way NAME ROUTES [OPTIONS]: plays the files, which are one word, and prints one line for good, or what is wrong. CARD: this memory card, else a new one
way()
{
    local n=$1 o=$out/$1 end last; read -ra routes <<< "$2"; shift 2
    mkdir -p "$o/san"; rm -f "$o"/*.raw "$o"/state.tsv "$o"/san/*
    if [ -n "${CARD:-}" ]; then cp "$CARD" "$o/card.raw" && cp "$CARD" "$o/san/card.raw" || return 1; fi
    "${BUILD:-build/native/opt}/route_run" "$iso" "${routes[@]}" --play --movies blank --card "$o/card.raw" --tape "$o/way.t2rec" --state "$o/state.tsv" "$@" > "$o/log" 2>&1 ||
        { echo "BAD  $n: $(grep -E 'NOT REACHED|route_run:' "$o/log" | tail -1 | cut -c1-200)"; echo "     $(tail -1 "$o/log")"; return 1; }
    end=$(tail -1 "$o/log")
    [ "${TAPES:-1}" = 1 ] || { echo "$n: good, $end"; return 0; }
    last=$(tail -1 "$o/state.tsv" | cut -f1)
    build/native/san/tape_run "$iso" "$o/way.t2rec" "$last" "$o/san" --movies blank --card "$o/san/card.raw" "$@" > "$o/san/log" 2>&1 && grep -q '^finished$' "$o/san/log" && ! grep -q 'runtime error:' "$o/san/log" ||
        { echo "BAD  $n under the sanitizers: $(grep -m3 -hE 'ERROR: Add|runtime error:|^tape_run:' "$o/san/log" | cut -c1-200 | tr '\n' ';')"; return 1; }
    cmp "$o/state.tsv" <(head -$((last + 1)) "$o/san/state.tsv") || { echo "BAD  $n: the run under the sanitizers is another one"; return 1; }
    echo "$n: good, the same run under the sanitizers, $end"
}

# Saves on the way, then starts again and loads
saving()
{
    way save "tests/routes/story/00_start.txt tests/routes/story/01_ST1N1.txt tests/routes/saving/1_save.txt" && CARD=$out/save/card.raw way load tests/routes/saving/2_load.txt
}

jobs=()
[ "${SAVING:-1}" = 0 ] || { saving & jobs+=($!); }
[ "${ROUTES:-}" = none ] || { way story "${ROUTES:-$(echo tests/routes/story/*.txt)}" & jobs+=($!); }
for l in ${LEVELS-$(cd tests/routes/levels && ls -- *.txt | sed 's/\.txt$//')}; do way "$l" "tests/routes/levels/$l.txt" --level "$l" & jobs+=($!); done
bad=0; for j in "${jobs[@]}"; do wait "$j" || bad=1; done
grep -hE '^[0-9]+: level ' "$out"/story/log 2>/dev/null | awk '{print $3 " from retrace " $1}' | tr -d : | paste -sd, | sed 's/,/, /g'
exit $bad
