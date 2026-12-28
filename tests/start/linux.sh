#!/bin/bash
# tests/start/linux.sh FILE.AppImage IMAGE CONTAINER...: the file that tools/package_linux.sh makes, as a player uses it, in containers of other distributions
# (docker.io/library/debian:11, ...), which have no network, no display and no sound. The file and the disc image lie in one folder with foreign letters.
#   In a container without a graphics driver: it starts, finds the image, says what is missing, and leaves nothing behind.
#   In one with the Vulkan loader and a driver (GPU=1 lends it the NVIDIA card of this computer): it draws, twice, starts anew after the console's reset, and plays
#   as every other build does, if STATE names a file that "jibolba --headless --tape TAPE --state STATE $OPTIONS" of another build has written.
# Environment: PODMAN (default podman), FUSE=1 (the file is mounted, else it unpacks itself), GPU, TAPE, STATE, OPTIONS (default --until 1500). Exit code 0: everything is good.
set -u
[ $# -ge 3 ] || { sed -n '2,8s/^# //p' "$0"; exit 2; }
F=$(realpath "$1") I=$(realpath "$2"); shift 2; D=$(mktemp -d); trap 'rm -rf "$D"' EXIT; bad=0
place="/player/Spiele für Zoë 漢字"
cat > "$D/inside.sh" <<'END'
cd "$1"; bad=0; log=$HOME/.local/share/jibolba/jibolba.log
is() { if [ "$1" = "$2" ]; then echo "good $3"; else echo "BAD  $3: $1, not $2"; tail -5 /tmp/out "$log" 2>/dev/null; bad=1; fi; }
has() { if grep -q "$1" "$2"; then echo "good $3"; else echo "BAD  $3: no \"$1\" in $2"; tail -5 /tmp/out "$2" 2>/dev/null; bad=1; fi; }
run() { timeout 900 ./Jibolba.AppImage --headless "$@" > /tmp/out 2>&1; }
timeout 60 ./Jibolba.AppImage --help > /tmp/out 2>&1; is $? 0 "it starts"; has "add-to-menu" /tmp/out "and has its options"
# The menu, in a folder with a blank, where versions with other pictures and another program have left something
export XDG_DATA_HOME="$HOME/my data"; icons=$XDG_DATA_HOME/icons/hicolor entry=$XDG_DATA_HOME/applications/jibolba.desktop
mkdir -p "$icons/scalable/apps" "$icons/96x96/apps" "$icons/128x128/apps"
for old in scalable/apps/jibolba.svg 96x96/apps/jibolba.png 128x128/apps/jibolba.png 128x128/apps/jibolba-1.png 128x128/apps/other.png; do echo old > "$icons/$old"; done
all() { (cd "$icons" && find . -type f | sort | tr '\n' ' '); }
./Jibolba.AppImage --add-to-menu > /tmp/out 2>&1; is $? 0 "it goes into the menu"; has "^Exec=\"$1/Jibolba.AppImage\" %f$" "$entry" "with its place"
has "^StartupWMClass=jibolba$" "$entry" "with the app id of the window"
icon=$(sed -n 's/^Icon=//p' "$entry"); case $icon in "$icons"/128x128/apps/jibolba-[0-9]*.png) is "$(cksum < "$icon")" "$(cksum < "$icons/128x128/apps/jibolba.png")" "with the file of its icon";; *) is "$icon" "a file" "with the file of its icon";; esac
for size in 16 24 32 48 64 128 256 512; do    # width and height, as a PNG file has them
    is "$(od -An -tu1 -j16 -N8 "$icons/${size}x$size/apps/jibolba.png" | tr -s ' ')" " 0 0 $((size / 256)) $((size % 256)) 0 0 $((size / 256)) $((size % 256))" "an icon of $size pixels"
done
is "$(all | wc -w)" 10 "nothing of older versions is left"; before=$(all)
./Jibolba.AppImage --add-to-menu > /tmp/out 2>&1; is "$(all)" "$before" "a second time changes nothing"
./Jibolba.AppImage --remove-from-menu > /tmp/out 2>&1; [ -e "$entry" ]; is $? 1 "the entry goes away again"; is "$(all)" "./128x128/apps/other.png " "and all icons but those of others"
unset XDG_DATA_HOME
run --until 30; code=$?; has "disc image $1/my game.iso" "$log" "the image beside the file is found"
if grep -q '^Graphics: ' "$log"; then
    is $code 0 "the first start"; grep '^Graphics: ' "$log"
    run --until 30; is $? 0 "the next start"; has " pictures" "$log" "with pictures"
    # X, B and START held from retrace 1300 on: the reset of the console
    ./Jibolba.AppImage --headless --verbose --tape /test/reset.t2rec > /tmp/reset 2>&1 & game=$!
    for _ in $(seq 240); do [ "$(grep -c '^Jibolba, 20' /tmp/reset)" -lt 2 ] && kill -0 $game 2> /dev/null || break; sleep 1; done
    is "$(grep -c '^Jibolba, 20' /tmp/reset | sed 's/^[2-9]$/again/')" again "a reset starts it anew"
    for p in /proc/[0-9]*; do case $(readlink "$p/exe") in */jibolba) kill -KILL "${p#/proc/}";; esac; done; wait $game 2> /dev/null
    if [ -e /test/state ]; then run --tape /test/tape --state /tmp/state $OPTIONS; is $? 0 "a tape"; is "$(sha1sum < /tmp/state)" "$(sha1sum < /test/state)" "gives the same run as elsewhere"; fi
else is $code 1 "without a graphics card it ends"; has "no graphics card was found" "$log" "and says so"; fi
# The files stay for a moment, for a second start. Whoever looks into mounted ones prolongs that, so only names are read here.
for _ in $(seq 60); do grep -q ' /tmp/\.mount_' /proc/mounts || ls -A /tmp | grep '^appimage_extracted' | grep -qv '\.lock$' || break; sleep 1; done; sleep 2
is "$(find /tmp -mindepth 1 -maxdepth 1 -type d)" "" "no files are left in /tmp"
exit $bad
END
python3 - "$D/reset.t2rec" <<'END'
import struct, sys
records = [struct.pack('<I', r) + struct.pack('>H', 0x1600 if r >= 1300 else 0) + bytes(12) for r in range(1, 1700)]
open(sys.argv[1], 'wb').write(b'T2REC2\n' + struct.pack('<I', len(records)) + b''.join(records))
END
options=(--rm --network none --tmpfs /tmp:exec,mode=1777 --tmpfs /player:mode=1777 -e HOME=/player -e LC_ALL=C.UTF-8 -e "OPTIONS=${OPTIONS:---until 1500}"
    -v "$F:$place/Jibolba.AppImage:ro" -v "$I:$place/my game.iso:ro" -v "$D:/test:ro")
[ -z "${STATE:-}" ] || cp "$STATE" "$D/state" && cp "${TAPE:-/dev/null}" "$D/tape" || exit 2
[ -z "${FUSE:-}" ] || options+=(--device /dev/fuse --cap-add SYS_ADMIN)
[ -z "${GPU:-}" ] || options+=(--device nvidia.com/gpu=all)
for c in "$@"; do
    echo "== $c"
    ${PODMAN:-podman} run "${options[@]}" "$c" sh /test/inside.sh "$place" 2>&1 | tee "$D/out"; [ "${PIPESTATUS[0]}" = 0 ] && ! grep -q '^BAD' "$D/out" || bad=1
done
exit $bad
