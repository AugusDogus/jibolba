#pragma once
// When things happen for a player: each retrace at its time, 59.94 in a second, and each picture as long after its retrace as the one before (beat.h has the rules).
//
// The game does not notice. It keeps the counted clock (sdk/os_time.h), in which a retrace comes when all threads wait, and only that moment is put off until the
// host's clock is there. So a player's run has the same steps as a tape has on any system. A computer that is far too slow plays slower.
//
// The game draws a picture right after a retrace and then waits for two more. The picture is handed to the drawing thread before that wait. With 60 pictures (the
// setting "framerate") each one of the game waits for one retrace more, and the picture in between (sdk/gx_between.h) is shown before it.
#include "beat.h"
#include <stdio.h>

namespace pace {
// From now on, for a game that Threads__Run starts later. The window has to be open.
void Start();

struct Counts {
    long long pictures;         // shown so far
    long long between;          // of these, in between two pictures of the game
    long long late;             // of these, more than 5 ms after their time
    long long rested;           // time that the game stood still because nobody could see it, in nanoseconds
    Beat::Counts beat;
    double delay;               // milliseconds from the retrace to the picture, now
};
Counts Read();
Counts ReadAnew();              // and the worst of beat counts from now on
void Log(FILE* file);           // a line for each picture, in ms: due, ready, shown, the delay, when the drawing thread woke for it, and the last known refresh of the screen; 0 ends it
}
