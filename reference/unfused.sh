#!/bin/bash
# unfused.sh [TAPE...]: plays the tapes in the reference once more, rounded as the port rounds, and writes $REF/unfused. After run.sh; 7 minutes with 5 at a time.
# Why: reference/README.md, "Rounding". tests/scripts and tests/state compare with these runs.
#   unfused/runs/TAPE                   as runs/TAPE
#   unfused/runs/TAPE/dumps/fN.spread   how far the decimals of fN.mem depend on the last digit (spread.py): SEEDS more runs of the six levels for the images 2000
#                                       and 3000, in which each result of the last 150 retraces that is not exact goes up or down at random
# Environment: REF, SEEDS (default 5), JOBS (default 5).
set -euo pipefail
HERE="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"; export HERE REF="${REF:-$HOME/.cache/jibolba/reference}"; J="${JOBS:-5}" S="${SEEDS:-5}"
export U="$REF/unfused"; mkdir -p "$U/runs"; ln -sfn ../tapes "$U/tapes"; ln -sfn ../bin "$U/bin"
[ $# -gt 0 ] || set -- $(grep -v '^#' "$HERE/tapes.txt" | cut -d'|' -f1)
TAK2_ROUNDING=unfused "$HERE/run.sh" -n "$J" -o "$U/runs" "$@"
one() {   # TAPE RETRACE SEED
  local g; g=$(grep "^$1 *|" "$HERE/tapes.txt" | cut -d'|' -f4 | xargs)
  TAK2_ROUNDING=$3:$(($2 - 150)) "$HERE/play.sh" "$U/random/$1.$2.$3" --goto-level $g --frames $(($2 + 1)) --replay "$REF/tapes/$1.t2rec" --ref-dumps "$2" && rm -f "$U/random/$1.$2.$3"/dumps/*.aram
}
export -f one; rm -rf "$U/random"
for t in "$@"; do case $t in ST*|DRM*) for f in 2000 3000; do for ((s = 1; s <= S; s++)); do echo "$t $f $s"; done; done;; esac; done | xargs -r -P "$J" -L1 bash -c 'one "$@"' one
for t in "$@"; do case $t in ST*|DRM*) for f in 2000 3000; do python3 "$HERE/spread.py" "$U/runs/$t/dumps/f$f" "$U/random/$t.$f."*/dumps/f$f.mem; done;; esac; done
rm -rf "$U/random"
