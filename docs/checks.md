# Checks

The port is right when it does what the console's program does. Two things show that:

- The same source gives the console's `main.dol`, byte for byte ([Contributing](contributing.md)).
- The runs of the port are compared with those of the *reference*: the console's program, translated by an older app that is not in this repository. [reference/README.md](../reference/README.md) says how it is made. Without it the checks that need it are left out or say so.

```sh
tools/check quick       # a few minutes
tools/check             # everything that belongs to the course of the game
tools/check m2          # what one sees, hears and does; needs a graphics card, no window opens
tools/check sound       # one part; the head of the script names them all
```

`TAK2_ISO` names your disc image; without it the one of `tools/setup/check_disc.py` is used. The programs of the tests are made by `cmake --build`; `build/native/opt` is the plain build, `build/native/san` one with sanitizers (`-DJIBOLBA_SANITIZE=ON`).

## Levels

```sh
build/native/san/level_run IMAGE ST1D1 1500 --input walk 7
```

plays 1,500 retraces of a level with input at random and prints where Tak goes. `tools/levels` prints one table: each of the 44 levels with input at random, on foot, on every button, through the guises and modes of the avatar, with its cutscenes, and with a death every few seconds. With the input `exits` each level also ends the way its scripts end it (the portal, the last fight, the last scene), and the next one begins, without the way through the level that a player would need; `triggers` first puts Tak into every trigger box. `tests/levels/exits.inc` says for each level what that takes. Whoever can act can look around with the mouse too: a camera that has the view for itself meanwhile has to be in `tests/levels/views.cpp`, with the reason. The sanitizers may find nothing, and the runs of the other builds, of Windows and with other values in new memory have to be the same in every actor, random number and tick of the clock. When two part, `tools/levels --where RUN INPUT LEVEL` names the first actor that differs. `JIBOLBA_SANITIZE` can also be `memory` (reads of memory that nobody has written), `strict` (every check for undefined behaviour) or `casts` (an object used as one of a class that it does not have, as a level script can cause it: `tools/levels --runs casts`); `tests/levels/known_*.txt` have what is known of these three.

## Tapes

`tape_run IMAGE TAPE LAST_RETRACE OUT` starts the game's own `main` with recorded input and writes one line of state for each retrace, in the terms of `reference/README.md`. `TAPE` is a file (`src/sdk/input_tape.h` has the format, the reference plays the same files) or `random:SEED`; `--record FILE` makes a new one, and so does `jibolba --record FILE` of what a player does; `--level LEVEL` leaves out the title. `tools/check tape` proves that a tape gives the same run again, and `tests/tape/look.py` in it that the view and the way of Tak follow the mouse at once. `tests/tape/look_opening.py` turns the view in a new game: in the cage, in the first fight, in the lesson about looking around, on a ledge, and in a rift with its own camera. `mouse:SEED` in place of `TAPE` moves a mouse at random, and clicks in the menus, `--view FILE` writes where the camera looks. `--real` takes the clock of the host, `--retrace-every N` lets threads change in the middle of things, `--gaps MS` finds stretches in which they cannot. `--sound FILE` writes all that is played. A tape that was recorded with movies needs their time: `--movies decoded`, `blank` or `skipped`.

## The story

`tests/routes/story` has the way through the story as goals, line by line (go there, beat this one, reach the next level), each with the input that reached it the last time. `tools/check routes` plays it from the title on, with a memory card, looks at every goal, and plays the same input once more under the sanitizers. `tests/routes/levels` has levels further on that the story does not reach yet, each from its entry; they are played at the same time.

`route_run` finds that input. It walks by a map of the ground that it makes with rays, fights, and where that is not enough divides itself into processes and tries. It only gives the game a controller. If a change of the game makes a known way fail, `route_run IMAGE ROUTE... --save` looks for another one from there on. `--live PIPE` takes lines one by one, `--tape FILE` writes the input for `tape_run`, `picture_run` and `jibolba`; the head of `tests/routes/route_run.cpp` explains the rest. `tests/routes/read_scripts.py` shows the scripts of a level as text, to find out what it waits for.

## Pictures

`picture_run IMAGE TAPE LAST_RETRACE OUT --shots 696,1900 --goto ST1D1 1000` plays a tape in the same way with Aurora behind the game's GX calls, without a window, and writes the pictures that the game ends at these retraces. `tools/check pictures` compares about 300 of them with the reference: at the same state of the game they are the same picture, mostly to the last pixel. `tests/aurora/places.txt` lists the places, and where the reference itself is wrong. These are pictures as on the console; `--look full` gives those with all that the port adds (smooth edges, light by the pixel, occlusion, bloom, colours), which `tests/aurora/look.py` checks. `--keys` gives the hints that a player with keyboard and mouse reads. `tests/aurora/wide.py` proves that a run is the same in wide pictures.

## Sound, movies, controllers

`tools/check sound` compares the music with the reference, where it is the same in every sample, and the voices: with `script_run --as-reference` they mix as the reference does, and the sum is then its sound, but for what `tests/sound/known.txt` explains. `tools/check movies` plays all files and compares their first frames with what the console's library makes of them. `tools/check input` plays through the menus with every kind of controller; they exist only in SDL, and real ones are hidden.

## Saved games and data

`tools/check saves` loads cards of the console's program and compares ours with them, also damaged and full ones; `tests/saves/card_dump.py CARD` shows what a card holds, without code of the port. `tools/check disc` converts the whole disc and puts it back, and gives the converter spoiled chunks (`chunk_damage IMAGE ROUNDS SEED` for more of them).

## Options menu

`options_run IMAGE SCRIPT OUT` presses buttons as a script says, writes pictures, and compares the settings with what the script expects; `tests/options/pages.txt` goes through every page of the Options menu, `hints.txt` through the hints with every kind of device and while the player cannot act, `list.txt` through the main menu as a list, with its logo and the original one, `pointer.txt` through all menus with the pointer of the mouse, with clicks at entries, beside them, and between two rows while the window rocks (`point`, `click`, `selected`; its pictures have a cross where the pointer is), `loaded.txt` loads a saved game of the first level, where the level's name comes before the first hint, and `controls.txt` compares the page *Controls* of the pause menu with what the mouse really does in each kind of level. A tape on which the pause menu was open says whether it had the order of the player's program (`T2REC6`), and every program that plays it shows that one; without a word about it the order is the console's. A tape through Options fits only a program with the same settings, which it lists in its log when the menu is opened.

## Numbers

`libc_test` compares the maths and printing with recorded sums and needs nothing of the game, so it is the first thing to run on a new system. The sums come from `tests/libc/reference.sh`, which compares 5 million calls of each function with the console's program. `function_run` does the same with single functions of the game ([tests/functions](../tests/functions/README.md)), and `tools/check state` with the memory of whole levels ([tests/state](../tests/state/README.md)).

## Other systems

`tools/cross --run` builds for Windows, Linux on ARM, macOS and Android and runs what Wine and QEMU can run. `tools/mac HOST`, started on Linux, builds and checks everything on a Mac that ssh reaches. Two systems can also be compared by hand:

```sh
tools/same_run build/native/opt IMAGE OUT                         # on both systems, REF or TAPES for the tapes of the reference
tools/same_run --compare OUT_OF_LINUX OUT_OF_MACOS
```

The folder for players of Windows is tested as a player uses it, under Wine: `tests/start/windows.sh OUT/Jibolba IMAGE`.

The app for macOS is tested without an image by `tests/start/macos.sh`, for both processors on a Mac with Apple silicon, and with one by `tools/mac HOST package`.

The AppImage for Linux is tested in containers of other distributions, which need podman and have no network, display or sound: `tests/start/linux.sh OUT/Jibolba-linux-x86_64.AppImage IMAGE docker.io/library/debian:11 docker.io/library/fedora:36`. The head of the script says how it also draws there.

Always give the player's program `--folder FOLDER` in a test, so that it does not touch your own saved games.
