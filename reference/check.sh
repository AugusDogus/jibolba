#!/bin/bash
# check.sh [TAPE...]: plays the tapes a second time and compares every file with runs/. Ends with 0 if all are equal.
set -uo pipefail
HERE="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"; REF="${REF:-$HOME/.cache/jibolba/reference}"
O="$REF/check.$$"; trap 'rm -rf "$O"' EXIT; bad=0
"$HERE/run.sh" -o "$O" "$@" > /dev/null || bad=1
for d in "$O"/*/; do n=$(basename "$d"); if diff -rq "$d" "$REF/runs/$n"; then echo "$n: equal, $(find "$d" -type f | wc -l) files"; else bad=1; fi; done
exit $bad
