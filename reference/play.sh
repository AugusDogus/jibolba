#!/bin/bash
# play.sh OUT [options of the app]: one run of the reference without window, sound and memory card. OUT gets the logs and dumps (reference/README.md); extra environment is inherited.
set -euo pipefail
REF="${REF:-$HOME/.cache/jibolba/reference}"
O="$1"; shift; mkdir -p "$O/home"; O="$(cd "$O" && pwd)"; rm -rf "$O/dumps"
export HOME="$O/home" XDG_DATA_HOME="$O/home" XDG_CONFIG_HOME="$O/home" XDG_CACHE_HOME="$O/home" TAK2_STATE_DIR="$O/home" TAK2_NO_BOX=1 SDL_AUDIO_DRIVER=dummy TAK2_HASH_NOSTACK=1 LC_ALL=C TZ=UTC
B="${BIN:-$REF/bin}"; cd "$O"
rc=0; timeout "${LIMIT:-900}" "$B/tak2" --dol "$B/main.dol" --env "$B/env" --iso "$B/game.iso" --headless --no-fmv --no-card --ref-out "$O" "$@" > "$O/log" 2>&1 || rc=$?
[ $rc = 0 ] || { echo "$O: the reference ended with code $rc"; tail -5 "$O/log" | cut -c1-300; }
rm -rf "$O/home"; exit $rc
