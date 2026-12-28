#!/bin/bash
# tests/shell/check.sh: the player's program with its window (tests/shell/window.sh), then the pictures in between (between.py). Exit code 0: all good.
# The window gets another size, goes to full screen and back, is minimized by the desktop, hidden, and put into the background as on a phone, with 30 and with 60
# pictures. The game has to take the course of tape_run each time, and to stand still for as long as nobody can see it. Waiting threads have to sleep (wakes.py).
# A slow disc may not stop the game while it plays.
# Without a graphics card that can draw into the window the player has to be told, and OpenGL ES in the settings must not keep the game from Vulkan.
# Environment: TAK2_ISO, REF as in tools/check. QUIET=1: nothing else runs on this computer, so the pictures also have to come evenly.
set -u
R=$(cd "$(dirname "$0")/../.." && pwd); cd "$R" || exit 1
ISO=${TAK2_ISO:-$R/orig/G2FE78/game.iso}; REF=${REF:-$HOME/.cache/jibolba/reference}; B=$R/build/native/opt; O=$R/build/native/levels/window; LAST=700; fail=0
command -v bwrap > /dev/null && command -v kwin_wayland > /dev/null && command -v xprop > /dev/null || { echo "window: bwrap (bubblewrap), kwin_wayland or xprop is missing"; exit 1; }
tape=$REF/tapes/ST1D1.t2rec; mkdir -p "$O/tape"
"$B/tape_run" "$ISO" "$tape" $LAST "$O/tape" --level ST1D1 > "$O/tape/log" 2>&1 || { echo "tape_run failed, see $O/tape/log"; exit 1; }
cat > "$O/minimize.sh" <<'END'
#!/bin/bash
# On the desktop of the program: asks for the icon of the window, minimizes it as a player does, and brings it back
s=$1/minimize.js
kwin() { echo "for (const w of workspace.windowList()) if (w.caption == \"Jibolba\") $1" > "$s"; qdbus6 org.kde.KWin "/Scripting/Script$(qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "$s" "$RANDOM")" org.kde.kwin.Script.run; }
until grep -q '^[4-9][0-9][0-9]	' "$1/state.tsv" 2> /dev/null; do sleep 0.1; done
[ "$SDL_VIDEO_DRIVER" != x11 ] || xprop -name Jibolba WM_CLASS _NET_WM_ICON > "$1/icon.txt" 2>&1
kwin "w.minimized = true;"; sleep 2; kwin "w.minimized = false;"
END
chmod +x "$O/minimize.sh"
play() {    # RATE VIDEO
    local o=$O/$1.$2 rest; mkdir -p "$o"; rm -f "$o/state.tsv"
    VIDEO=$2 DURING=$O/minimize.sh timeout 280 tests/shell/window.sh "$o" "$B/jibolba" "$ISO" --folder "$o/folder" --set window=960x720 --level ST1D1 --tape "$tape" --until $LAST --set framerate=$1 \
        --state "$o/state.tsv" --pace-log "$o/pace.txt" --at 150 1500x700 --at 200 full-screen --at 250 full-screen --at 300 hide+1000+show --at 350 background+1000+foreground || { echo "BAD  $1 $2: see $o"; return 1; }
    cmp -s "$O/tape/state.tsv" "$o/state.tsv" || { echo "BAD  $1 $2: another course than that of tape_run, $o/state.tsv"; return 1; }
    [ $2 != x11 ] || grep -q "Icon (128 x 128)" "$o/icon.txt" || { echo "BAD  $1 $2: the window has no icon: $(head -2 "$o/icon.txt")"; return 1; }
    # by this name a panel finds the entry in the menu, and its icon (StartupWMClass in assets/linux/jibolba.desktop). SDL takes the same for the app id on Wayland
    [ $2 != x11 ] || grep -q '^WM_CLASS.* = "jibolba", "jibolba"$' "$o/icon.txt" || { echo "BAD  $1 $2: the window does not belong to jibolba.desktop: $(head -1 "$o/icon.txt")"; return 1; }
    rest=$(sed -n 's/.* ms lost, \([0-9]*\).* ms at rest$/\1/p' "$o/folder/jibolba.log")
    # hidden and in the background for a second each, minimized for two, of which a busy desktop may take its part before it says so
    [ "${rest:-0}" -ge 2200 ] || { echo "BAD  $1 $2: the game stood still for ${rest:-0} ms, not for the 4000 in which nobody could see it"; return 1; }
    echo "good $1 pictures, $2: $(grep " pictures, " "$o/folder/jibolba.log")"
    [ "${QUIET:-0}" = 0 ] || tests/shell/gaps.py "$o/pace.txt" --least 95
}
wakes() {   # the threads sleep while they wait. On a busy computer they wait less, so what is too much here is too much everywhere
    local o=$O/wakes; mkdir -p "$o"
    timeout 280 "$B/jibolba" "$ISO" --headless --folder "$o/folder" --set framerate=60 --level ST1D1 --tape "$tape" --until 1100 > "$o/log" 2>&1 & local p=$!
    if tests/shell/wakes.py "$o/folder" --after 4 --seconds 8 --most 500 > "$o/wakes.txt" 2>&1; then echo "good wakes: $(tail -1 "$o/wakes.txt")"
    else echo "BAD  wakes: the first or the drawing thread wakes more than 500 times a second"; cat "$o/wakes.txt"; fail=1; fi
    wait $p || { echo "BAD  wakes: the program failed, see $o/log"; fail=1; }
}
slow_disc() {   # each part of the image takes 0.1 s the first time: the game may wait so for the level and the begin of its music, and not again every two seconds
    local o=$O/slow_disc waited; mkdir -p "$o"
    timeout 280 "$B/jibolba" "$ISO" --headless --folder "$o/folder" --level ST1N1 --slow-disc 100 --until 3000 > "$o/log" 2>&1 || { echo "BAD  slow disc: the program failed, see $o"; return 1; }
    waited=$(sed -n 's/.* waited for the disc, \([0-9]*\).*/\1/p' "$o/folder/jibolba.log")
    [ "${waited:-9999}" -le 2000 ] || { echo "BAD  slow disc: the game waited ${waited:-?} ms for music and voices, although they should be read ahead"; return 1; }
    echo "good slow disc: the game waited $waited ms for the first pieces of music and voices, and not for the later ones"
}
no_card() { # VIDEO: Vulkan has no driver, and OpenGL ES at most the processor. A zenity of our own takes the message and presses OK
    local o=$O/no_card.$1; rm -rf "$o"; mkdir -p "$o/bin"
    printf '#!/bin/bash\n[ "$1" = --version ] && echo 4.0.0 || printf "%%s\\n" "$@" >> %q\n' "$o/message" > "$o/bin/zenity"; chmod +x "$o/bin/zenity"
    VIDEO=$1 timeout 100 tests/shell/window.sh "$o" env PATH="$o/bin:$PATH" VK_DRIVER_FILES=/nonexistent LIBGL_ALWAYS_SOFTWARE=1 "$B/jibolba" "$ISO" --folder "$o/folder" --until 30 > /dev/null
    [ "$(cat "$o/exit")" = 1 ] && grep -q "no graphics card was found" "$o/message" || { echo "BAD  no graphics card, $1: ended with $(cat "$o/exit") and not with 1 and a message, see $o"; return 1; }
    echo "good no graphics card, $1: the player is told"
}
opengl() {  # Dawn cannot draw into a window of Wayland with it
    local o=$O/opengl; rm -rf "$o"; mkdir -p "$o"
    timeout 100 tests/shell/window.sh "$o" "$B/jibolba" "$ISO" --folder "$o/folder" --set graphics=opengles --until 30 && grep -q "^Graphics: Vulkan" "$o/folder/jibolba.log" ||
        { echo "BAD  opengles on Wayland: the game did not go on with Vulkan, see $o"; return 1; }
    echo "good opengles on Wayland: $(grep "^Graphics: " "$o/folder/jibolba.log")"
}
no_card wayland || fail=1
no_card x11 || fail=1
opengl || fail=1
play 60 wayland || fail=1
play 30 x11 || fail=1
wakes
slow_disc || fail=1
JOBS=${JOBS:-6} BUILD=$B TAK2_ISO=$ISO REF=$REF tests/shell/between.py || fail=1
exit $fail
