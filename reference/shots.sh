#!/bin/bash
# shots.sh OUT F1,F2,... [options of the app]: pictures of a run at these retraces, drawn in a headless compositor (no window on the desktop). For looking only: the renderer
# does not change the run, but pictures of the game stay out of repositories
set -euo pipefail
REF="${REF:-$HOME/.cache/jibolba/reference}"; T=$HOME/.cache/jibolba/linux/build/port/t
O="$1" F="$2"; shift 2; mkdir -p "$O/h" "$O/r"; O="$(cd "$O" && pwd)"; cd "$O"; B="$REF/bin"
export BOXHOME="$O/h" BOXRUN="$O/r" TAK2_STATE_DIR="$O/h" GS="-W 640 -H 480 -w 640 -h 480 -r 60" TZ=UTC LC_ALL=C
timeout "${LIMIT:-600}" "$T/gs.sh" "$B/tak2" --dol "$B/main.dol" --env "$B/env" --iso "$B/game.iso" --window --mute --fast --no-fmv --no-card --screenshot "$O/s%05d.png" --shot-frames "$F" --shot-exit "$@" > "$O/log" 2>&1 || echo "rc $?"
rm -rf "$O/h" "$O/r"; ls "$O"/*.png | wc -l
