#!/bin/bash
# tests/start/windows.sh FOLDER IMAGE: the folder that tools/package_windows.py makes, as a player uses it, under Wine and without a window: started from a folder
# with foreign letters and with the disc image beside the program. The first start, the next one, two at once and the game's reset.
# Needs a graphics card. Everything is in a folder made for the test, with a Windows of its own. TMPDIR must have 1 GB, or share blocks with IMAGE.
set -u
D=$(mktemp -d); P="$D/Spiele für Zoë 漢字/Jibolba"; bad=0; export WINEPREFIX=$D/wine WINEDEBUG=-all WINEDLLOVERRIDES="winemenubuilder.exe,mscoree,mshtml="
trap 'wineserver -k; wineserver -w; rm -rf "$D"' EXIT
mkdir -p "${P%/*}"; cp -r "$1" "$P"; cp --reflink=auto "$2" "$P/my game.iso"; cd "$P" || exit 1
unset DISPLAY WAYLAND_DISPLAY
is() { if [ "$1" = "$2" ]; then echo "good $3"; else echo "BAD  $3: $1, not $2"; tail -5 "$F/jibolba.log" 2>/dev/null; bad=1; fi; }
has() { if tr -d '\r' < "$2" | grep -q "$1"; then echo "good $3"; else echo "BAD  $3: no \"$1\" in $(basename "$2")"; bad=1; fi; }
# cmd: Wine kills a program whose graphics driver takes more than a second to end, and its exit code is lost
run() { timeout "${LIMIT:-300}" wine cmd /c jibolba.exe --headless "$@" > "$D/out" 2>&1; }
game() { for p in $(pgrep -f 'jibolba.exe +--headless'); do grep -qzx "WINEPREFIX=$WINEPREFIX" "/proc/$p/environ" 2>/dev/null && ! grep -qz 'cmd' "/proc/$p/cmdline" && echo "$p"; done; }       # of this test only
timeout 300 wineboot -i > "$D/out" 2>&1
U=$WINEPREFIX/drive_c/users; U=$U/$(ls "$U" | grep -vx Public | head -1)/AppData; F=$U/Local/Jibolba; S=$U/Roaming/Jibolba/settings.conf

run --until 30; is $? 0 "the first start"; has 'disc image .*für Zoë 漢字.*my game.iso' "$F/jibolba.log" "finds the image beside the program"; is "$([ -s "$S" ] && echo yes)" yes "and writes a settings file"
run --until 30; is $? 0 "the next start"; has "pictures" "$F/jibolba.before.log" "keeps the log of the one before"
run --until 100000 & first=$!
for _ in $(seq 240); do sleep 1; [ -n "$(game)" ] && grep -q "disc image" "$F/jibolba.log" && break; done; sleep 5
run --until 30; is $? 1 "a second program at the same time ends"
kill $(game); wait $first

# X, B and START held from retrace 1300 on: the reset of the console
python3 - "$P/reset.t2rec" <<'END'
import struct, sys
records = [struct.pack('<I', r) + struct.pack('>H', 0x1600 if r >= 1300 else 0) + bytes(12) for r in range(1, 1700)]
open(sys.argv[1], 'wb').write(b'T2REC2\n' + struct.pack('<I', len(records)) + b''.join(records))
END
timeout 400 wine cmd /c jibolba.exe --headless --tape reset.t2rec > "$D/out" 2>&1 &
again=; for _ in $(seq 380); do sleep 1; grep -q "the game was reset" "$F/jibolba.before.log" 2>/dev/null && [ -n "$(game)" ] && { again=yes; break; }; done
is "$again" yes "a reset starts the program anew"
exit $bad
