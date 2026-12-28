#!/bin/bash
# gone.sh: the disc image goes away while the game runs, and comes back (tape_run --no-disc): while it starts, while a level loads, in a cutscene's file, in speech, in music
# and in a movie. The game has to wait and then to go on: the level is reached, the music plays again, and the sanitizers find nothing. 1 minute.
# Environment: BUILD (default build/native/san), TAK2_ISO, JOBS as for tools/check. Exit code 0: good.
set -u
cd "$(dirname "$0")/../.." || exit 1
B=${BUILD:-build/native/san}; ISO=${TAK2_ISO:-orig/G2FE78/game.iso}; O=$B/gone; mkdir -p "$O"; export B ISO O
# Down and A in the main menu, and then no button: one would skip the movies, or pause a level (sdk/input_tape.h)
python3 - "$O/a.t2rec" <<'EOF'
import struct, sys
records = [struct.pack('<I', r) + struct.pack('>H', 4 if 520 <= r < 524 else 0x100 if 560 <= r < 564 else 0) + bytes(12) for r in range(1, 570)]
open(sys.argv[1], 'wb').write(b'T2REC2\n' + struct.pack('<I', len(records)) + b''.join(records))
EOF
gone() {        # NAME FROM TO LAST AFTER [OPTIONS]: AFTER is an operation of the disc that has to come after the image is back
    local n=$1 from=$2 to=$3 last=$4 after=$5 o=$O/$1; shift 5; mkdir -p "$o"; rm -f "$o"/*
    timeout 900 "$B/tape_run" "$ISO" "$O/a.t2rec" "$last" "$o" --no-disc "$from-$to" "$@" > "$o/log" 2>&1
    if ! grep -q '^finished$' "$o/log" || grep -qE 'runtime error:|ERROR: Add' "$o/log"; then echo "BAD  $n: it did not reach retrace $last"; grep -vE '^( |null)' "$o/log" | tail -3 | cut -c1-240
    elif [ "$(grep -c 'cannot be read (file' "$o/log")" != 1 ] || ! grep -q 'can be read again' "$o/log"; then echo "BAD  $n: the drive has to say once that the image is gone, and that it is back"
    elif awk -F'\t' -v a="$from" -v b="$to" '$1 > a && $1 < b && $3 == "read"' "$o/files.tsv" | grep -q .; then echo "BAD  $n: something was read without an image"
    elif ! awk -F'\t' -v b="$to" '$1 >= b { print $3 " " $4 }' "$o/files.tsv" | grep -qx "$after"; then echo "BAD  $n: no \"$after\" after retrace $to"
    else echo "good $n"; fi
}
export -f gone
xargs -P "${JOBS:-6}" -L1 bash -c 'gone "$@"' _ <<'RUNS' | tee "$O/result"
start 10 200 600 "read VoiceOverDB.tup"
load 1 300 1500 "stream ST1D1.ADP" --level ST1D1
cutscene 80 300 1500 "read D1Estab.cut" --level ST1D1
speech 300 600 1500 "read d1estab.dsp" --level ST1D1
music 1200 1500 2100 "stream ST1D1.ADP" --level ST1D1
movie 720 900 3500 "read dave.DBL" --movies decoded
RUNS
[ "$(grep -c ^good "$O/result")" = 6 ]
