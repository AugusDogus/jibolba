#!/bin/bash
# program.sh BUILD IMAGE OUT: the player's program with a tape through its Options menu, without a window: what it has written into its settings file, and that
# "Quit Game" in the main menu and Escape on the title screen lead out of it. The tape is made by options_run with the settings that the program has.
set -u
b=$1 iso=$2 o=$3; t=$(dirname "$0"); bad=0
rm -rf "$o/player"; mkdir -p "$o/start" "$o/program" "$o/title" "$o/player" || exit 1
is() { if [ "$1" = "$2" ]; then echo "good $3"; else echo "BAD  $3: \"$1\", not \"$2\""; bad=1; fi; }
make() { timeout 1200 "$b/options_run" "$iso" "$t/$1.txt" "$o/$1" --cache "$o" "${@:2}" > "$o/$1.log" 2>&1 || { tail -5 "$o/$1.log"; echo "the tape could not be made"; exit 1; }; }
play() { SDL_AUDIO_DRIVER=dummy timeout 1200 "$b/jibolba" --folder "$o/player" --disc "$iso" --headless --tape "$o/$1/tape.t2rec" --until "${@:2}" > "$o/play.log" 2>&1; }
value() { sed -n "s/^$1 = \([^# ]*\).*/\1/p" "$o/player/settings.conf"; }

# Movies would take their time in front of the title; a small picture is quick on a busy graphics card.
printf 'movies = off\nwindow = 640x480\n' > "$o/player/settings.conf"
make start; play start 1300
has=$(sed -n 's/^The Options menu has: //p' "$o/player/jibolba.log" | head -1)
[ -n "$has" ] || { tail -n 5 "$o/play.log" "$o/player/jibolba.log"; echo "BAD  the program has opened no Options menu"; exit 1; }
echo "the program has: $has"
is "$(cat "$o/player/settings.conf")" "$(printf 'movies = off\nwindow = 640x480\ndisc = %s' "$iso")" "looking changes nothing but the disc image"
# Two of the three games in the form of a .gci: the head of the file, and blocks with anything in them. The first is picked in the menu, twice.
gci() { python3 -c 'import struct, sys; sys.stdout.buffer.write(struct.pack(">6sBB32sIIHHBBHHI", b"G2FE78", 255, 0, sys.argv[1].encode(), 0, 0, 0, 1, 4, 0, 5, 10, 0xFFFF).ljust(64, b"\xff")[:64] + bytes(range(256)) * 320)' "$1"; }
gci Tak2b.sav > "$o/picked save.gci"
make program --only "$(sed 's/ *style//; s/ /,/g' <<< "$has")"; play program 6000 --card "$o/player/card.raw" --pick "$o/picked save.gci"; is $? 0 "Quit Game ends the program"
! grep -q "pictures, .* late" "$o/player/jibolba.log" "$o/play.log" || { echo "BAD  the program ended with the tape, not by the menu"; bad=1; }
is "$(value rumble)" 0.7 "rumble, without what was given up"; is "$(value fullscreen)" on "full screen"; is "$(value sound)" mono "mono"
is "$(python3 tests/saves/card_dump.py "$o/player/card.raw" | grep -c '^G2FE78 Tak2b.sav: 10 blocks')" 1 "the saved game that was picked is on the card"
is "$(grep -c "saved game was added from $o/picked save.gci" "$o/player/jibolba.log")" 1 "it was added once"
is "$(grep -c 'already has a Game 2' "$o/player/jibolba.log")" 1 "and refused the second time"
mv "$o/player/jibolba.log" "$o/menu.log"
make title --only "$(sed 's/ *style//; s/ /,/g' <<< "$has")"; play title 3000
is "$? $(cat "$o/player/jibolba.log" "$o/play.log" | grep -c 'pictures, .* late')" "0 0" "\"Quit?\" on the title screen ends the program"
exit $bad
