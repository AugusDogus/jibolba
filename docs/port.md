# The port

The game's C++ source, compiled for the host: the system that runs it. An older app runs the machine code of the console's program, translated to C++; it is the reference that the port is compared with ([reference/README.md](../reference/README.md)). It is not in this repository.

The game itself is in `src/game` and `include/game`. What the host needs there stands under `#if __GNUC__ >= 3` or behind a macro of `include/port`, which vanishes for the console. The other folders beside it (`src/dolphin`, `src/libc`, `src/libm`, `src/libsn`, `src/libgcc`, `src/Runtime`, `src/bink`, `src/zlib`) are the console's libraries: only the build of the console's program uses them, but for a few files that `CMakeLists.txt` names.

| Folder | What it has |
|---|---|
| `include/port` | what the game's source uses of the port: types, casts, script cells, declarations of the console's libraries |
| `src/data` | conversion of the disc's data, script cells, the game's heap and stacks |
| `src/sdk` | the console's libraries, one file for each; `gx_*.cpp` lead to Aurora, which draws, and are the only ones with its headers; `null_*.cpp` are stubs for what is still missing (`null_functions.h` says how they work) |
| `src/clib` | names that C and C++ parts of the game share; the console's maths, printing, reading and sorting, with its results to the last bit |
| `src/probe` | check of the order in which the game's units start |
| `tests` | programs and data of the checks |
| `tools/check` | builds and checks everything, the console's program too |
| `tools/levels` | plays the levels with six kinds of input in several builds, compares every actor, and finds where two runs part |
| `tools/stubs` | lists the stubs a program still uses, and compares their prototypes with the game's |
| `tools/cross` | builds for Windows, Linux on ARM, macOS and Android on one system, runs what Wine and QEMU can run |
| `cmake/toolchains` | the compilers for these systems, for `-DCMAKE_TOOLCHAIN_FILE=` |

```sh
cmake -S . -B build/native/san -G Ninja -DJIBOLBA_SANITIZE=ON     # or build/native/opt without the option
cmake --build build/native/san
build/native/san/level_run IMAGE ST1D1 1500 --input walk 7
tools/check quick
tools/cross --run
```

`tools/levels` prints one table: each of the 44 levels with input at random, on foot, on every button, through the guises and modes of the avatar, and with its cutscenes. The sanitizers may find nothing, and the runs of the other builds, of Windows and with other values in new memory have to be the same in every actor, random number and tick of the clock. When two part, `tools/levels --where RUN INPUT LEVEL` names the first actor that differs. `JIBOLBA_SANITIZE` can also be `memory` (reads of memory that nobody has written) or `strict` (every check for undefined behaviour); `tests/levels/known_*.txt` have what is known of these two.

`tape_run IMAGE TAPE LAST_RETRACE OUT` starts the game's own `main` with recorded input and writes one line of state for each retrace, in the terms of `reference/README.md`. `TAPE` is a file (`src/sdk/input_tape.h` has the format, the reference plays the same files) or `random:SEED`; `--record FILE` makes a new one, `--level LEVEL` leaves out the title. `tools/check tape` proves that a tape gives the same run again.

The data of the disc is converted while a file loads, chunk by chunk (`src/data/chunk_converter.cpp`): the console's byte order and 4-byte links go in, structures of the host come out. Where the members lie on the console is in `file_layouts.inc`, which `tools/make_layouts.sh` generates. Nothing in a file is trusted: a damaged chunk, or one of another game, ends the program with a message that names the file and the place, or calls `gChunkFault`. `tools/check disc` converts the whole disc and puts it back, and gives the converter spoiled chunks (`chunk_damage IMAGE ROUNDS SEED` for more of them).

`picture_run IMAGE TAPE LAST_RETRACE OUT --shots 696,1900 --goto ST1D1 1000` plays a tape in the same way with Aurora behind the game's GX calls, without a window, and writes the pictures that the game ends at these retraces. `tools/check pictures` compares about 300 of them with the reference: at the same state of the game they are the same picture, mostly to the last pixel. `tests/aurora/places.txt` lists the places, and where the reference itself is wrong.

Threads and tasks of the game have stacks of their own in the arena and take turns on one thread of the host (`src/sdk/os_thread.h`). A program starts the game with `Threads__Run`. Time is counted, not measured, until `Time__UseHostClock` (`src/sdk/os_time.h`): every run is then the same. `tape_run` has `--real` for the clock of the host, `--retrace-every N` to let threads change in the middle of things, and `--gaps MS` to find stretches in which they cannot.

The sound comes in ticks of 5 ms with the retraces (`src/sdk/ai.h`): music, voices and movies add their samples up, and a sound device or a file gets the sum. The game never waits for the device: about 60 ms of sound lie in between (`src/shell/sound_queue.h`), and they are played up to 1.5 % faster or slower, so that the two clocks stay together. `tape_run` with `--sound FILE` writes all that is played. `tools/check sound` compares the music with the reference; it is the same in every sample.

The build needs clang and nothing from the disc: the program reads the image when it starts.

The game never calls the host's `sinf`, `sprintf` or `atof`: `src/clib/game_libc.h` gives it the console's under names of their own, and `tools/check libc` fails if a unit uses the host's. `libc_test` compares the results with recorded sums and needs nothing of the game, so it is the first thing to run on a new system. The sums come from `tests/libc/reference.sh`, which compares 5 million calls of each function with the translated program.
