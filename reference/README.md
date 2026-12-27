# The reference

The translated app (`runtime/`, commit c9913f4) with `reference.patch`: the console's own program, run without instructions, dates or real time having any influence. The native port is compared with what it writes. On the shared computer it is ready in `REF=$HOME/.cache/jibolba/reference`; nothing that comes out of it belongs into a repository.

| In `$REF` | |
|---|---|
| `runs/TAPE/` | the results, **ready to use**: logs, sound and memory images of each tape |
| `unfused/runs/TAPE/` | the same with the rounding of the port, see "Rounding"; what `tests/scripts` and `tests/state` compare with |
| `tapes/TAPE.t2rec` | the input, 18 bytes for each retrace (format: `runtime/src/replay.h`, `T2REC2`) |
| `bin/` | the program, its tables, `main.dol` and a link to the disc image |
| `port/` | the frozen clone |
| `tools/` | these scripts |

```sh
./build.sh                  # makes $REF from nothing (3 minutes); REF, TAK2_ISO, TAK2_LINUX choose the places
./run.sh [TAPE...]          # plays tapes into $REF/runs; -o DIR another place, -r records them anew from tapes.txt
./unfused.sh [TAPE...]      # after run.sh: plays them with the rounding of the port into $REF/unfused (7 minutes)
./check.sh [TAPE...]        # plays them again and compares every file with $REF/runs; 0 if all are equal
./play.sh OUT --replay T.t2rec --frames N --ref-dumps 4000,loaded:ST1D1 [--goto-level LEVEL RETRACE] [--wav F]     # one run of your own
./shots.sh OUT F1,F2 [...]  # pictures of a run at these retraces, in a headless compositor; for looking only
```
All nine tapes take 40 s with 5 at a time. Run heavy ones through `ncap`.

After a change of the reference make it in a second folder first (`REF=...`, for all scripts and for the checks), and bring up to date what the tests know of its runs: `kNotBegun` in `tests/scripts/script_run.cpp`, `tests/scripts/reached.txt`, `tests/state/known_differences.txt`, `same` in `tools/check`.

## Tapes

`tapes.txt` has the presses, warps and images. No memory card, no movies, stereo, one controller. A warp is not on the tape: the host does it at that retrace (below).

| Tape | Retraces | What happens |
|---|---:|---|
| `boot` | 1600 | legal text, "No Memory Card found", continue without save, title from 624, nothing pressed there |
| `menu` | 3400 | title, main menu, load game and back, extras, options with two changed settings, Dinky Games: d_Tmpl starts at 2602 |
| `newgame` | 6000 | title, main menu, New Adventure, ST1N1 starts at 1260; Tak obeys from 2061 |
| `ST1D1` `ST1N1` `ST1RR2` `ST2RAA` | 6000 | the same way, warp at 1500, the level starts at 1572; Tak obeys from 2297, 2373, 1631, 2237 |
| `ST2MJINT` `DRMFORT` | 8000 | the same; long cutscenes first, Tak obeys from 4833 and 4027 |

From retrace 1600 on the input is random (stick, all buttons, START every 700). That it moves Tak was seen by runs with other random input: from the retraces above on he is elsewhere. In what is left of the tape he goes 180 (`ST1N1`) to 930 units (`ST1RR2`).

## Files of a run

Text files are separated by tabs and have a line of headings. `retrace` is the number of retraces since the start, the only clock for comparisons.

| File | One line for | Columns |
|---|---|---|
| `script.tsv` | each call of a native function by a script, in the order in which they begin | retrace; the script instance as `"name"#serial` (`CActor::serial`; without a number if it has no actor); script thread 0 to 3; name as given to `ts_RegisterNative`, `(missing)` after it if there is none; arguments in the order in which `ts_PopInt`, `ts_PopFloat`, `ts_PopString` took them; results given to `ts_PushInt`, `ts_PushFloat` |
| | an event | retrace, `#`, event, argument |
| `state.tsv` | each retrace, before anything else happens in it | retrace; `gTime.frame`, `.now`, `.ms`; seeds of `gRandom`, `particleRandom`, `swooshRandom` and of `rand()`, hexadecimal; level id (`gGame->setup.level`); position of the first player or `-`; sound ticks so far |
| `files.tsv` | each disc and ARAM operation | retrace; number of waiting calls so far (below); `open`, `read`, `callback`, `cancel`, `stream`, `stream_cancel`, `stream_end`, `to_aram`, `from_aram`; file; offset (in the ARAM for the last two); length; result, for `callback` the argument it got |
| `events.tsv` | each event | retrace, event, argument |
| `sdk.tsv` | each function outside the game's units that the game called | name, calls, retrace of the first. Made when the run ends, in the order of addresses |
| `dumps.tsv` | each memory image | retrace, name, hash of the memory, hash of the ARAM (`hash_bytes` in `runtime/src/replay.h`) |
| `dumps/NAME.mem` | | the memory 0x7E000000 to 0x81800000, big-endian: offset = address - 0x7E000000. Up to 0x7EC00000 it is the virtual heap, 0x80000000 is at 0x2000000. 56 MB with holes, about 23 MB on the disk (`cp --reflink`) |
| `dumps/NAME.aram` | | the 16 MB of the ARAM. The virtual heap is not in it: the reference has it in the memory |
| `sound.wav` | | all that was played: voices and music, 32 kHz, stereo, 16 bits |
| `log` | | messages of the app; every 100 retraces `[hash]` of the memory without stacks and of the ARAM |

**Values in `script.tsv`**: `5` an integer; `0.5f` a float with 9 digits; `"text"` with `\"`, `\\` and `\x0a`; `actor:"name"#serial`; `instance:"name"#serial` (a `ts_Actor`); `static:Symbol` a function or variable of the program, `static:?` a place inside one; `address` any other integer that would be a valid address, so also a number such as a colour with 0x80 or 0x81 at the top. What a native reads from the stack without the three functions is not there.

**Events**: `mode` CGameMgr::SetMode; `card` a result of the CARD library; `movie` queued (none is shown); `goto` the warp; `change_level` CWorld::ChangeLevel; `open` the archive of a level is about to be loaded; `archive` it is in the memory; `loaded` CWorld::Init calls LoadingScreen::End; `update` first CWorld::Update of the level. The images `archive_LEVEL`, `loaded_LEVEL`, `update_LEVEL` are taken at the last three, `fN` at retrace N where the line of `state.tsv` is written. Everything from `open` to `loaded` happens within one retrace.

Members of classes: `dw.py` and `walk.py` in `realport/oracle` read them from ProDG's debug information. Addresses of variables: `config/G2FE78/symbols.txt`.

## Rules of time, to be the same in the native port

"The game" is the code of `game/units` in `splits.txt`: 0x800034A0 to 0x80188030 and 0x801AADF0 to 0x8030B950. Calls from inside the SDK do not count for anything here.

1. **Threads.** One runs until it waits, or until it makes a thread of higher priority (lower number) ready by a message, a mutex or OSResumeThread. Then the ready thread with the highest priority runs, among equals the one that was created first.
2. **A retrace** comes when no thread is ready, and only then. However long something takes, no retrace passes. Its order: the number goes up; the clock is raised to `retraces * 675675`; the line of `state.tsv`, images, and the warp; sound ticks; all callbacks of disc and ARAM, also those that these add; the threads in VIWaitForRetrace become ready; the function given to VISetPreRetraceCallback, with the number of the retrace. The end of the tape is after the state line of the last retrace.
3. **Clock.** Each OSGetTime and OSGetTick of the game gives `now = max(now + 5000, retraces * 675675)`, 40.5 million a second.
4. **Callbacks of disc and ARAM.** `W` counts the *waiting calls* of the game: OSGetTime, OSGetTick, DVDGetCommandBlockStatus, DVDGetDriveStatus, ARGetDMAStatus, OSDisableInterrupts, VIWaitForRetrace, OSReceiveMessage, OSSleepThread. It goes up when the call begins, once also for a call that blocks, also inside callbacks. The data of a read or DMA is there at once. Its callback goes to the end of a queue with a due number: `W + 2` for DVDReadAsyncPrio and the four functions of the audio stream with a callback, `W + 1` for ARStartDMA (the ARQ library runs on top of it and starts its next piece in this callback). When a waiting call ends outside a callback, callbacks are taken from the front of the queue as long as the first one is due, on the thread that made the call. DVDCancel calls the waiting callbacks of its file at once with -3.
5. **Controllers.** PADRead gives the record of the tape for the present retrace to port 1; ports 2 to 4 have the error -1. No record: all zero.
6. **Sound.** At each retrace `a += 16.6833 / 5`; while `a >= 1`: `a -= 1` and, once AIStartDMA was called, one tick of 5 ms: 160 pairs of samples are played, then AX computes the next ones and calls the game's callback.
7. **GXReadDrawSync** gives the new token from the third call after GXSetDrawSync on, or when the next one is set.
8. **Answers**: CARDProbe 0, CARDProbeEx -3; date 11 October 2004, 12:34:56, a Monday (day 284 counted from 0); OSGetSoundMode 1; OSGetConsoleType 0x10000002; DVDGetDriveStatus 0; ARGetBaseAddress 0x4000, ARGetSize 0x1000000; arena 0x80417500 to 0x81700000; VIGetTvFormat, OSGetResetButtonState, PADReset 0; PADRead 1.
9. **Movies** are not shown: FmvQueue::PlayNext and PlayNextIdle set their `done` to 1 and return 0. At each retrace, with the state line, `gGame->idleTime` is set to 0, so the title starts none by itself.
10. **The warp** at its retrace, outside the threads: `level = CGameMgr__FindLevel(gGame, name)`, `SaveGame__CancelRestore(gGame->saveGame, level)`, `CWorld__StartVolumeFade(gWorld, 0.75, 1)`, `CWorld__ChangeLevel(gWorld, level, 0)`.

## Rounding

The console has one instruction for a product with a sum (`fmadds` and its relatives) and rounds once. The port rounds the product and then the sum, because not every processor has such an instruction. One last digit of difference is enough to let a run part after some time: in `newgame` Tak's speed differs from retrace 2688 on, and at 3196 a script gets 17 instead of 18 for a picture of an animation.

In `ST1RR2` the first bit differs in the first step of the level, retrace 1572 (`FloatingBody::Step`, `Cross(ownForward, back)`, 0x800DBBC4), the river makes it larger, and in retrace 2300 the kayak bounces off a wall once on the console and twice here.

`TAK2_ROUNDING=unfused` lets the reference round these instructions twice, too; nothing else changes. `unfused.sh` plays all tapes that way. The port then makes the same script calls as the console's program, with the same random numbers and clock, to the end of eight tapes. In `newgame`, `ST1D1`, `ST1N1` and `ST2RAA` Tak's place has the same bits in every retrace. `ST1RR2` parts at 2449 for another reason: `AvatarModeRoam` begins on surface 0 in the port and on none on the console. With that put right it goes on to 3767, where he touches a wall in the river and the last digit decides how.

`TAK2_ROUNDING=SEED:RETRACE` also makes each result of single precision that is not exact go up or down at random from that retrace on. So one can see whether a difference may come from the last digit: such runs then differ by as much. In `ST1RR2` with `SEED:3690` six of six runs leave the way of the unfused run at 3767, by 0.08 to 1.6. `unfused.sh` makes five of them for each image that `tests/state` compares, and `spread.py` writes next to the image how far each decimal went.

What is left between the port and the unfused runs is the order of sums and products: the console's compiler was allowed to change it (`-ffast-math`).

## Not there

Records of single draws and of single voices, two players on the tape, a memory card (`--card` of the app works with a window only), movies, other levels. The mixer of the reference is simpler than the console's (head of `runtime/src/ax_dsp.h`), and the disc needs no time.
