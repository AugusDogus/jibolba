# The player's program: window, pace, pictures

`jibolba IMAGE` (src/shell/main.cpp) is the program for a player. The files of `src/shell` have the headers of SDL and Aurora instead of the game's; `main.cpp` and `game_*.cpp` are the ones that need the game's.

**The game does not notice the clock.** It keeps the counted one (`src/sdk/os_time.h`): a retrace comes when all threads wait, and `src/shell/pace.cpp` only puts that moment off until it is due, 59.94 times a second. So a player's run has the steps of a tape on every system. A computer that is too slow plays slower.

**A picture is shown a fixed time after its retrace.** The game draws it right after a retrace and then waits for two more; it is handed to Aurora's drawing thread before that wait. The time is just long enough that nearly all pictures are ready by then, and follows what the last seconds have needed. Showing each one as soon as it is ready would make them come unevenly.

**No tearing.** The window takes pictures by "mailbox" where the system has it, and else in a queue (`ChooseQueue` in `window.cpp`).

**While nobody can see the window** (minimized, hidden, a phone's background) the game stands still, and the time does not count.

Tests: `tests/shell/window.sh OUT COMMAND` runs a program on a virtual desktop that nobody sees, `tests/shell/gaps.py` says how evenly the pictures came (`--pace-log`).
