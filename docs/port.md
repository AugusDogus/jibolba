# The port

The game's C++ source, compiled for the host: the system that runs it. An older app runs the machine code of the console's program, translated to C++; it is the reference that the port is compared with ([reference/README.md](../reference/README.md)). It is not in this repository.

The game itself is in `src/game` and `include/game`. What the host needs there stands under `#if __GNUC__ >= 3` or behind a macro of `include/port`, which vanishes for the console. The other folders beside it (`src/dolphin`, `src/libc`, `src/libm`, `src/libsn`, `src/libgcc`, `src/Runtime`, `src/bink`, `src/zlib`) are the console's libraries: only the build of the console's program uses them, but for a few files that `CMakeLists.txt` names.

| Folder | What it has |
|---|---|
| `include/port` | what the game's source uses of the port: types, casts, script cells, declarations of the console's libraries |
| `src/data` | conversion of the disc's data, script cells, the game's heap and stacks |
| `src/sdk` | the console's libraries, one file for each; `gx_*.cpp` lead to Aurora, which draws, and are the only ones with its headers; `null_*.cpp` are stubs for what is still missing (`null_functions.h` says how they work) |
| `src/shell/start` | the start of the player's program (`app.h`): folders, log, one instance, settings file, disc image, messages. `platform_*.cpp` is all that differs from system to system |
| `src/options` | the settings and the pages that the port adds to the game's Options menu; `options.h` says how a part of the port carries out a setting |
| `src/movies` | the decoder of the movies, which leads to FFmpeg |
| `src/clib` | names that C and C++ parts of the game share; the console's maths, printing, reading and sorting, with its results to the last bit |
| `src/probe` | check of the order in which the game's units start |
| `tests` | programs and data of the checks |
| `tools/check` | builds and checks everything, the console's program too |
| `tools/levels` | plays the levels with six kinds of input in several builds, compares every actor, and finds where two runs part |
| `tools/stubs` | lists the stubs a program still uses, and compares their prototypes with the game's |
| `tools/cross` | builds for Windows, Linux on ARM, macOS and Android on one system, runs what Wine and QEMU can run |
| `tools/mac` | builds and checks the port on a Mac in the network, without a window or a sound there |
| `tools/same_run` | plays all levels and tapes on any Unix, and compares the runs of two systems |
| `cmake/toolchains` | the compilers for these systems, for `-DCMAKE_TOOLCHAIN_FILE=` |

```sh
cmake -S . -B build/native/san -G Ninja -DJIBOLBA_SANITIZE=ON     # or build/native/opt without the option
cmake --build build/native/san
build/native/san/level_run IMAGE ST1D1 1500 --input walk 7
tools/check quick
tools/cross --run
```

`tools/package_linux.sh OUT` puts the player's program into a folder with the libraries that must lie beside it, for the computer that built it or one like it.

On macOS (13 or newer, with Xcode, CMake and Ninja) the first two lines are the same, and the target `app` makes `Jibolba.app`. `tools/mac HOST`, started on Linux, builds and checks everything on a Mac that ssh reaches: the runs have to be those of Linux, the pictures those of the reference. Two systems can also be compared by hand:

```sh
tools/same_run build/native/opt IMAGE OUT                         # on both systems, REF or TAPES for the tapes of the reference
tools/same_run --compare OUT_OF_LINUX OUT_OF_MACOS
```

For Windows (10 of 2019 or newer, 64 bits) the program is built on Linux with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw), whose folder is `LLVM_MINGW`. The folder that this makes starts by a double click and needs nothing that Windows does not have; a DLL that a player might miss stops the script:

```sh
tools/cross windows-x86_64
tools/package_windows.py OUT                                      # OUT/Jibolba and OUT/Jibolba-windows-x86_64.zip
tests/start/windows.sh OUT/Jibolba IMAGE                          # uses it as a player does, under Wine
```

`tools/arm64_sysroot.py FOLDER` fetches what a build with pictures for 64-bit ARM needs of Debian; then `ARM64_SYSROOT=FOLDER tools/cross --run linux-arm64-debian` builds it and draws under QEMU with Mesa's software renderer, a picture in 0.2 to 4 seconds.

`tools/levels` prints one table: each of the 44 levels with input at random, on foot, on every button, through the guises and modes of the avatar, and with its cutscenes. The sanitizers may find nothing, and the runs of the other builds, of Windows and with other values in new memory have to be the same in every actor, random number and tick of the clock. When two part, `tools/levels --where RUN INPUT LEVEL` names the first actor that differs. `JIBOLBA_SANITIZE` can also be `memory` (reads of memory that nobody has written) or `strict` (every check for undefined behaviour); `tests/levels/known_*.txt` have what is known of these two.

`tape_run IMAGE TAPE LAST_RETRACE OUT` starts the game's own `main` with recorded input and writes one line of state for each retrace, in the terms of `reference/README.md`. `TAPE` is a file (`src/sdk/input_tape.h` has the format, the reference plays the same files) or `random:SEED`; `--record FILE` makes a new one, `--level LEVEL` leaves out the title. `tools/check tape` proves that a tape gives the same run again.

The data of the disc is converted while a file loads, chunk by chunk (`src/data/chunk_converter.cpp`): the console's byte order and 4-byte links go in, structures of the host come out. Where the members lie on the console is in `file_layouts.inc`, which `tools/make_layouts.sh` generates. Nothing in a file is trusted: a damaged chunk, or one of another game, ends the program with a message that names the file and the place, or calls `gChunkFault`. `tools/check disc` converts the whole disc and puts it back, and gives the converter spoiled chunks (`chunk_damage IMAGE ROUNDS SEED` for more of them).

`picture_run IMAGE TAPE LAST_RETRACE OUT --shots 696,1900 --goto ST1D1 1000` plays a tape in the same way with Aurora behind the game's GX calls, without a window, and writes the pictures that the game ends at these retraces. `tools/check pictures` compares about 300 of them with the reference: at the same state of the game they are the same picture, mostly to the last pixel. `tests/aurora/places.txt` lists the places, and where the reference itself is wrong. These are pictures as on the console; `--look full` gives those with all that the port adds (smooth edges, light by the pixel, occlusion, bloom, colours), which `tests/aurora/look.py` checks. [Aurora](aurora.md) says how that is made.

`src/shell/input.h` has the controllers, the keyboard, the touch screen and the motors. The first port is player 1; a controller takes the lowest free port when a button on it is pressed for the first time, and gets it back after it was pulled out. By the place of the buttons A is the lower one, B the left, X the right and Y the upper one, on every controller; Z is the right bumper, L and R are the triggers. On the keyboard: Return A, Backspace B, X, C for Y, V for Z, Q and E for L and R, Space for START, the arrows, WASD for the stick and IJKL for the C stick; all but the arrows can be changed in the Options menu. Escape is START where the game pauses and goes on, and B in every other menu; F9 changes between the original look and the player's. `tools/check input` plays through the menus with each of them; it needs no real device and hides those that are there.

The movies are Bink files. `src/sdk/bink.cpp` takes the place of the console's library: it reads them, and it counts in retraces when a frame is due and in ticks of the sound where the sound is, so neither the decoder nor the speed of the computer changes the course of the game. FFmpeg's libavcodec decodes behind `src/movies/decoder.h`; the first configuration builds it with nothing but Bink (`extern/movies.cmake`), as two shared libraries that belong beside the program and may be replaced. A program shows movies after `Movies__Use(MovieDecoder__Find())`. Built with `-DJIBOLBA_MOVIES=OFF` there is no decoder, and the game goes on as if each movie were over at once. A tape that was recorded with movies needs their time: `Movies__KeepTime()` shows black pictures of the same length then, and the run is the same (`tape_run --movies decoded`, `blank` or `skipped`). `tools/check movies` plays all files, compares their first frames with what the console's library makes of them, and plays the game with the movies of the start, the title, the menu and the levels.

Pictures wider than 4:3 (`Gfx__SetPictureShape`, `picture_run --aspect 21:9`) show more of the level at the sides, from a wider projection and a second volume for culling (`View::wideFrustum`); menus and texts stay in the middle, and plain areas that touch an edge of the 4:3 screen go on to the edge of the picture. The game asks what was drawn: particles live and actors move their bones only while they are seen, and Tak's boat feels the drops that fall into the water. All that still goes by the 4:3 picture. What only the sides show has particles (`effects/side_particles.cpp`) and poses (`models/side_poses.cpp`) of its own, so the run is the same at every width: `tests/aurora/wide.py`.

The memory card is a file with the bytes of a card of the console (`src/sdk/card.h`, `card_image.h`), as Dolphin has them in `MemoryCardA.USA.raw`: cards of Dolphin and of the older app can be put in its place, and ours in theirs. `Card__Import` copies a single save out of a `.gci` file. The file is replaced as a whole when a save is complete, so whatever stops the program leaves the old card or the new one. A program gives the game a card with `Card__Insert`; without it the slot is empty. The player's card is `card/MemoryCardA.USA.raw` in his folder; the first time it is copied from the older app, if that is there, and `--import-save FILE.gci` adds a save. A save is in the console's layout and byte order (`include/port/save_order.h`): each `SaveRestore` turns its record with `SAVE_ORDER`, from sizes that `tools/make_layouts.sh` generates. A new member in a record needs that script and nothing else. Script variables with addresses are the one thing that cannot go from one program to another; `src/game/script/thread_state.cpp` says what becomes of them. `tools/check saves` proves all this; `tests/saves/card_dump.py CARD` shows what a card holds, without code of the port.

Threads and tasks of the game have stacks of their own in the arena and take turns on one thread of the host (`src/sdk/os_thread.h`). A program starts the game with `Threads__Run`. Time is counted, not measured, until `Time__UseHostClock` (`src/sdk/os_time.h`): every run is then the same. `tape_run` has `--real` for the clock of the host, `--retrace-every N` to let threads change in the middle of things, and `--gaps MS` to find stretches in which they cannot.

The sound comes in ticks of 5 ms with the retraces (`src/sdk/ai.h`): music, voices and movies add their samples up, and a sound device or a file gets the sum. The game never waits for the device: about 60 ms of sound lie in between (`src/shell/sound_queue.h`), and they are played up to 1.5 % faster or slower, so that the two clocks stay together. `tape_run` with `--sound FILE` writes all that is played. `tools/check sound` compares the music with the reference; it is the same in every sample.

The 64 voices of the console's sound library are `src/sdk/ax.cpp`, with `ax_mixer.cpp` for what the sound processor did, `mix.cpp` for the volumes and `axfx.cpp` for the reverb. They have what the game uses: ADPCM samples, linear interpolation, two channels, one auxiliary bus. With `script_run --as-reference` they mix as the reference does, and the sum with the music is then its sound in every sample, but for the sounds that `tests/sound/known.txt` explains. In the game they do two things better than the reference, as the console does: a voice that is cut off fades within a few milliseconds instead of clicking, and speech keeps the history of its decoder where its buffer begins anew.

`jibolba` is the player's program (`src/shell/main.cpp`; `--help` has its options). It looks for the disc image in this order: the one in its settings, one beside the app (any name; `.iso`, `.rvz`, `.ciso`, `.gcz` and others), the one that the player picks in the system's file dialog, which it then remembers. Each is checked before the game begins: the right game, region and revision, not cut short, the data in its `main.dol` as they should be. Nothing else of the disc is needed. The settings file is `settings.conf`; `src/shell/start/settings.cpp` has the table of its keys, which are those of the older app. The first start takes the older app's values over.

| | settings | memory card | log (and that of the run before) | compiled pipelines |
|---|---|---|---|---|
| Linux | `~/.config/jibolba` | `~/.local/share/jibolba` | with the card | `~/.cache/jibolba` |
| macOS | `~/Library/Application Support/Jibolba` | the same | `~/Library/Logs/Jibolba` | `~/Library/Caches/Jibolba` |
| Windows | `%APPDATA%\Jibolba` | the same | `%LOCALAPPDATA%\Jibolba` | `%LOCALAPPDATA%\Jibolba\cache` |

`--folder FOLDER` puts all of them into one folder; use it for every test, so that no test touches a player's saves. If the program dies, it writes the place into the log and starts itself once more only to tell the player.

`options_run IMAGE SCRIPT OUT` presses buttons as a script says, writes pictures, and compares the settings with what the script expects; `tests/options/pages.txt` goes through every page of the Options menu. Only a program that calls `options::ShowPages` has these pages. The others open the original screen, so that tapes go the same way as in the reference. Which settings the menu has depends on what the program provides, and so does the way of a tape through it: a tape through Options fits only a program with the same settings, which it lists in its log when the menu is opened. The game itself does not notice any setting of these pages.

The build needs clang and nothing from the disc: the program reads the image when it starts.

A comparison with something that is no number (0 / 0, or a variable of a script that nobody has set) is false by the rules of C++. The console's compiler had `-ffast-math` and did not care: it turned `if (a < b) x();` into "jump over it if a >= b", so there `x()` runs for a NaN. Limits like `if (v < lo) v = lo;` therefore turn a NaN into a number on the console, and leave it here. Where a NaN can come, the source says `if (!(a >= b))`: that is the same code on the console, and the same decision everywhere. `tools/compares FILE:LINE` says for each comparison of the source which way the console goes, `tools/compares --nan` plays the levels and lists the places where a NaN is made or compared, and `function_run --zeros` calls the single functions with input that leads to 0 / 0.

The game never calls the host's `sinf`, `sprintf` or `atof`: `src/clib/game_libc.h` gives it the console's under names of their own, and `tools/check libc` fails if a unit uses the host's. `libc_test` compares the results with recorded sums and needs nothing of the game, so it is the first thing to run on a new system. The sums come from `tests/libc/reference.sh`, which compares 5 million calls of each function with the translated program.
