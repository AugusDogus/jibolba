#!/bin/bash
# run.sh [-r] [-n JOBS] [-o DIR] [TAPE...]: plays tapes (all of them without a name) and writes DIR/TAPE (default: runs/). -r records them anew first, from tapes.txt.
# Ends with 1 if a run failed.
set -euo pipefail
HERE="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"; export HERE REF="${REF:-$HOME/.cache/jibolba/reference}"
export REC="" OUT="$REF/runs"; JOBS=5
while getopts "rn:o:" o; do case $o in r) REC=1;; n) JOBS=$OPTARG;; o) OUT="$OPTARG";; *) exit 2;; esac; done; shift $((OPTIND - 1))
mkdir -p "$OUT" "$REF/tapes"; OUT="$(cd "$OUT" && pwd)"
trim() { local s="$1"; s="${s#"${s%%[![:space:]]*}"}"; printf '%s' "${s%"${s##*[![:space:]]}"}"; }
one() {
  local n f d g z p; IFS='|' read -r n f d g z p < <(grep "^$1 *|" "$HERE/tapes.txt") || { echo "no tape $1 in tapes.txt"; return 1; }
  f=$(trim "$f"); d=$(trim "$d"); g=$(trim "$g"); z=$(trim "$z"); local a=(--frames "$f") w=(); [ -z "$g" ] || a+=(--goto-level $g)
  if [ -n "$REC" ]; then for x in $p; do w+=(--press "$x"); done; ( [ -z "$z" ] || export TAK2_FUZZ="$z"; "$HERE/play.sh" "$OUT/$1.recording" "${a[@]}" "${w[@]}" --record "$REF/tapes/$1.t2rec" ) || return 1; fi
  "$HERE/play.sh" "$OUT/$1" "${a[@]}" --replay "$REF/tapes/$1.t2rec" --ref-dumps "$d" --wav "$OUT/$1/sound.wav" --hash-every 100 || return 1
  if [ -n "$REC" ]; then for x in script state files events; do cmp "$OUT/$1/$x.tsv" "$OUT/$1.recording/$x.tsv" || return 1; done; rm -rf "$OUT/$1.recording"; fi
  echo "$1: $(tail -1 "$OUT/$1/state.tsv" | cut -f1) retraces, $(grep -vc '	#	' "$OUT/$1/script.tsv") script calls"
}
export -f one trim
[ $# -gt 0 ] || set -- $(grep -v '^#' "$HERE/tapes.txt" | cut -d'|' -f1)
printf '%s\n' "$@" | xargs -P "$JOBS" -I{} bash -c 'one {}'
