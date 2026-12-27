# The player's program: window, pace, pictures

`jibolba IMAGE` (src/shell/main.cpp) is the program for a player. The files of `src/shell` have the headers of SDL and Aurora instead of the game's; `main.cpp` and `game_*.cpp` are the ones that need the game's.

**The game does not notice the clock.** It keeps the counted one (`src/sdk/os_time.h`): a retrace comes when all threads wait, and `src/shell/pace.cpp` only puts that moment off until it is due, 59.94 times a second. So a player's run has the steps of a tape on every system. A computer that is too slow plays slower.

**A picture is shown a fixed time after its retrace.** The game draws it right after a retrace and then waits for two more; it is handed to Aurora's drawing thread before that wait. The time is just long enough that nearly all pictures are ready by then, and follows what the last seconds have needed. Showing each one as soon as it is ready would make them come unevenly.

**60 pictures** (the setting "framerate"). The game goes on in steps of 30 a second. The port shows one more picture between each two: the commands of the new picture once more, with every place halfway between the last picture and this one. The game's drawing code says what belongs together, with calls that the console's program does not have (`include/port/between.h`): cameras, things, bones with their joints, vertices that the game changes itself, particles, quads on the screen, textures that move, shadows, lights. `src/sdk/gx_between.cpp` keeps the commands of a picture, writes the halfway numbers over the real ones, which have the same length, sends that, and then sends the picture as it was. So the game's own pictures do not change by it. After a jump of the camera there is nothing in between, and none on a computer that would be late with the game's own picture. It costs one retrace more until a picture is seen.

**Waiting.** A thread that waits for a time sleeps once for all but the last two milliseconds (`src/sdk/host_clock.h`), and one that waits for another thread sleeps until that one wakes it. `BeginPicture` waits itself for the drawing thread, and `extern/idle_worker.h` lets that thread sleep while it has nothing to draw: Aurora would look again every 0.1 and every 1 ms.

**The window is black until the first picture.** Aurora would show it in the middle of its start. It stays hidden until `gx_main::Show`, which draws a black picture at once: with Direct3D under Wine an empty window is white.

**No tearing.** The window takes pictures by "mailbox" where the system has it, and else in a queue (`ChooseQueue` in `window.cpp`).

**While nobody can see the window** (minimized, hidden, a phone's background) the game stands still, and the time does not count.

`F11` and `Alt`+`Enter` switch to full screen and back; the picture keeps its shape in any window, and the window takes the shape of the picture when the player chooses another one.

Tests: `tools/check window`. `tests/shell/window.sh OUT COMMAND` runs a program on a virtual desktop that nobody sees, `tests/shell/gaps.py` says how evenly the pictures came (`--pace-log`), `tests/shell/wakes.py` how often the threads of a running program wake, `tests/shell/between.py` looks at the pictures in between.
