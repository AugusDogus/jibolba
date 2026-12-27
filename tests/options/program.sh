#!/bin/bash
# program.sh BUILD IMAGE OUT: the player's program with a tape through its Options menu, without a window: what it has written into its settings file, and that
# "Quit Game" ends it. The tape is made by options_run with the settings that the program has.
set -u
b=$1 iso=$2 o=$3; t=$(dirname "$0"); bad=0
rm -rf "$o/player"; mkdir -p "$o/start" "$o/program" "$o/player" || exit 1
is() { if [ "$1" = "$2" ]; then echo "good $3"; else echo "BAD  $3: \"$1\", not \"$2\""; bad=1; fi; }
make() { timeout 1200 "$b/options_run" "$iso" "$t/$1.txt" "$o/$1" --cache "$o" "${@:2}" > "$o/$1.log" 2>&1 || { tail -5 "$o/$1.log"; echo "the tape could not be made"; exit 1; }; }
play() { SDL_AUDIO_DRIVER=dummy timeout 1200 "$b/jibolba" --folder "$o/player" --disc "$iso" --headless --tape "$o/$1/tape.t2rec" --until $2 > "$o/play.log" 2>&1; }
value() { sed -n "s/^$1 = \([^# ]*\).*/\1/p" "$o/player/settings.conf"; }

# Movies would take their time in front of the title; a small picture is quick on a busy graphics card.
printf 'movies = off\nwindow = 640x480\n' > "$o/player/settings.conf"
make start; play start 1300
has=$(sed -n 's/^The Options menu has: //p' "$o/player/jibolba.log" | head -1)
[ -n "$has" ] || { tail -n 5 "$o/play.log" "$o/player/jibolba.log"; echo "BAD  the program has opened no Options menu"; exit 1; }
echo "the program has: $has"
is "$(cat "$o/player/settings.conf")" "$(printf 'movies = off\nwindow = 640x480\ndisc = %s' "$iso")" "looking changes nothing but the disc image"
make program --only "$(sed 's/ *style//; s/ /,/g' <<< "$has")"; play program 5000; is $? 0 "Quit Game ends the program"
! grep -q "pictures, .* late" "$o/player/jibolba.log" "$o/play.log" || { echo "BAD  the program ended with the tape, not by the menu"; bad=1; }
is "$(value rumble)" 0.7 "rumble, without what was given up"; is "$(value fullscreen)" on "full screen"; is "$(value sound)" mono "mono"
exit $bad
