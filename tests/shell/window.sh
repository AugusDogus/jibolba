#!/bin/bash
# window.sh OUT COMMAND...: runs a program with a window on a desktop of its own (KWin, virtual, 1920x1080, 60 Hz) that nobody sees, without input devices, without
# sound, with its own home folder. OUT/log: what it printed.
#   DESKTOP="gamescope -W 1280 -H 960 -r 60"   another one, that takes "-- COMMAND". Needs bwrap, and kwin_wayland or gamescope.
#   VIDEO=x11       through Xwayland.   DURING=SCRIPT   runs beside the program on the same desktop, with OUT as its argument
set -u
R=$(cd "$(dirname "$0")/../.." && pwd); [ $# -ge 2 ] || { sed -n '2,6s/^# //p' "$0"; exit 2; }
mkdir -p "$1/user"; O=$(cd "$1" && pwd); shift
case "$O/ $(realpath -m "$1")" in /tmp/*|*" /tmp/"*) echo "window.sh: OUT and the program must not lie in /tmp, because the desktop has a /tmp of its own"; exit 2;; esac
unset DISPLAY WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS PULSE_SERVER XAUTHORITY SESSION_MANAGER
printf '#!/bin/bash\nexport SDL_VIDEO_DRIVER=%q\n' "${VIDEO:-wayland}" > "$O/inner.sh"
[ -z "${DURING:-}" ] || printf '%q %q > %q 2>&1 &\n' "$(realpath "$DURING")" "$O" "$O/during.log" >> "$O/inner.sh"
{ printf '%q ' "$@"; printf '> %q 2>&1\necho $? > %q\n' "$O/log" "$O/exit"; } >> "$O/inner.sh"; chmod +x "$O/inner.sh"; echo none > "$O/exit"
desk=(dbus-run-session -- kwin_wayland --virtual --width 1920 --height 1080 --xwayland --no-lockscreen --exit-with-session "$O/inner.sh")
[ -z "${DESKTOP:-}" ] || desk=($DESKTOP --backend headless -- "$O/inner.sh")
HOME=$O/user XDG_RUNTIME_DIR=/tmp/run SDL_AUDIO_DRIVER=dummy SDL_JOYSTICK_HIDAPI=0 XDG_DATA_HOME=$O/user/data XDG_CONFIG_HOME=$O/user/config XDG_CACHE_HOME=$O/user/cache \
    bwrap --dev-bind / / --tmpfs /dev/input --tmpfs /run/user --tmpfs /tmp --perms 1777 --dir /tmp/.X11-unix --perms 0700 --dir /tmp/run -- "${desk[@]}" > "$O/desktop.log" 2>&1
[ "$(cat "$O/exit")" = 0 ] || { echo "the program ended with $(cat "$O/exit"):"; tail -5 "$O/log" 2> /dev/null; exit 1; }
