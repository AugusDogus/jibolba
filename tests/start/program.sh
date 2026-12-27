#!/bin/bash
# tests/start/program.sh PROGRAM IMAGE: the player's program from outside, without a window: no image, the first start, the next one, two at once, a crash and
# the game's reset. Needs a graphics card. All its files are in a folder that is made for the test.
set -u
P=$(realpath "$1"); I=$(realpath "$2"); D=$(mktemp -d); F=$D/player; bad=0
trap 'rm -rf "$D"' EXIT
export HOME=$D/home SDL_AUDIO_DRIVER=dummy; mkdir "$HOME"; unset DISPLAY WAYLAND_DISPLAY XDG_CONFIG_HOME XDG_DATA_HOME XDG_CACHE_HOME APPIMAGE
is() { if [ "$1" = "$2" ]; then echo "good $3"; else echo "BAD  $3: $1, not $2"; tail -5 "$F/jibolba.log" 2>/dev/null; bad=1; fi; }
has() { if grep -q "$1" "$2"; then echo "good $3"; else echo "BAD  $3: no \"$1\" in $(basename "$2")"; bad=1; fi; }
run() { timeout 120 "$P" --folder "$F" --headless "$@" > "$D/out" 2>&1; }

run --until 30; is $? 1 "no image: it ends"; has "needs your own disc image" "$F/jibolba.log" "and says what it needs"
run --disc "$I" --until 30; is $? 0 "with an image"; has "^disc = $I" "$F/settings.conf" "which it remembers"
run --until 30; is $? 0 "the next start"; has "disc image $I" "$F/jibolba.log" "with the same image"; has "pictures" "$F/jibolba.before.log" "and the log of the one before is kept"
is "$(ls -A "$HOME")" "" "nothing is written into the home folder"

"$P" --folder "$F" --headless --until 100000 > "$D/first" 2>&1 & first=$!
for _ in $(seq 100); do grep -q "disc image" "$F/jibolba.log" && [ -e "$F/jibolba.before.log" ] && break; sleep 0.1; done; sleep 2
run --until 30; is $? 1 "a second program at the same time ends"; has "already running" "$D/out" "and says why"
if [ "$(uname)" = Darwin ]; then kill -KILL $first; wait $first 2> /dev/null        # macOS would show whoever sits there a report of the crash
else kill -SEGV $first; wait $first 2> /dev/null; is $? 139 "a crash ends as a crash"; has "The program has died: signal 11" "$F/jibolba.log" "and the log has the place"; fi
has "^Graphics: " "$F/jibolba.log" "and the graphics card"; sleep 2; is "$(ls -A "$HOME")$(cat "$D/first")" "" "and no other program is started"

printf 'no save' > "$D/no.gci"; run --until 30 --import-save "$D/no.gci"; is $? 0 "a wrong file to import"; has "was not copied to the memory card" "$F/jibolba.log" "is refused with a reason"
mkdir -p "$F/card"; head -c 100000 /dev/urandom > "$F/card/MemoryCardA.USA.raw"; before=$(sha1sum < "$F/card/MemoryCardA.USA.raw"); run --until 700; is $? 0 "a file that is no memory card"
is "$(sha1sum < "$F/card/MemoryCardA.USA.raw")" "$before" "is not touched before the player says so"; rm -r "$F/card"

# X, B and START held from retrace 1300 on: the reset of the console
python3 - "$D/reset.t2rec" <<'EOF'
import struct, sys
records = [struct.pack('<I', r) + struct.pack('>H', 0x1600 if r >= 1300 else 0) + bytes(12) for r in range(1, 1700)]
open(sys.argv[1], 'wb').write(b'T2REC2\n' + struct.pack('<I', len(records)) + b''.join(records))
EOF
"$P" --folder "$F" --headless --verbose --tape "$D/reset.t2rec" > "$D/reset" 2>&1 & reset=$!      # it keeps its number when it starts anew
for _ in $(seq 240); do [ "$(grep -c "^Jibolba, 20" "$D/reset")" -lt 2 ] && kill -0 $reset 2> /dev/null || break; sleep 1; done; kill -KILL $reset; wait $reset 2> /dev/null
is "$(grep -c "the game was reset" "$D/reset" | sed 's/[1-9][0-9]*/some/')" some "a reset"; is "$(grep -c "^Jibolba, 20" "$D/reset" | sed 's/^[2-9]$/again/')" again "starts the program anew"
exit $bad
