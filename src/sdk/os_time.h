#pragma once
// The clock of the game, 40.5 million ticks a second, and with it the question when the next retrace comes.
//
// Counted (from the start): nothing here looks at a clock of the host, so every run is the same (rules 2 and 3 of reference/README.md). A retrace
// lifts the clock to retraces * 675,675, each question then moves it by 5,000 ticks, and a retrace comes when all threads wait.
//          With gWaitForDueTime the same retraces come at their real time: that is how a player gets the game (src/shell/pace.h).
// Real (after Time__UseHostClock): the clock is the host's, and a retrace comes every 675,675 ticks, also in the middle of something long.
enum { kTicksPerSecond = 40500000, kTicksPerRetrace = 675675 };      // 59.94 retraces a second

void Time__UseHostClock();
void Time__UseHostDate();           // saves get the date of the computer also with the counted clock. Nothing in the game depends on it but what the menus show of a save
long long Time__Ask();              // what OSGetTime gives

// For the threads (os_thread.cpp).
bool Time__IsRetraceDue();
void Time__WaitForRetrace();        // all threads wait: with the real clock, sleeps until the next retrace

// Called before each retrace of the counted clock, when all threads wait. 0: retraces follow each other as fast as the computer can.
extern void (*gWaitForDueTime)();

// For tests: a retrace comes with every so many polls (Threads__Poll) as well, so that threads change in the middle of things. 0: never.
void Time__RetraceEvery(int polls);
