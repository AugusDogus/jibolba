#pragma once
// When things happen for a player: each retrace at its time, 59.94 in a second, and each picture as long after its retrace as the one before.
//
// The game does not notice. It keeps the counted clock (sdk/os_time.h), in which a retrace comes when all threads wait, and only that moment is put off until the
// host's clock is there. So a player's run has the same steps as a tape has on any system. A computer that is too slow plays slower.
//
// The game draws a picture right after a retrace and then waits for two more. The picture is handed to the drawing thread before that wait, and shown a certain time
// after the retrace it began with: just so much later that nearly every picture is ready by then. That time follows what the last seconds have needed.
//
// With 60 pictures (the setting "framerate") each one of the game waits for one retrace more, and the picture in between (sdk/gx_between.h) is shown before it.
#include <stdio.h>

namespace pace {
// From now on, for a game that Threads__Run starts later. The window has to be open.
void Start();

struct Counts {
    long long pictures;         // shown so far
    long long between;          // of these, in between two pictures of the game
    long long late;             // of these, more than a millisecond after their time
    long long lost;             // time that the game stood still because the computer was too slow, in nanoseconds
    long long rested;           // and because nobody could see it
    double delay;               // milliseconds from the retrace to the picture, now
};
Counts Read();
void Log(FILE* file);           // a line for each picture: due, ready, shown (ms), and the delay; 0 ends it
}
