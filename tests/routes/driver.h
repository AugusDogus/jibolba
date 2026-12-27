#pragma once
// The thread of thoughts that plays: an ordinary function on a stack of its own, which gives the game the controller of one retrace after the other.
#include "keys.h"
#include <vector>

void Driver__Start(void (*play)());         // it takes the place of the controllers; when `play` returns, nothing is pressed any more
void Driver__Give(U16 buttons, int x, int y);      // from inside `play`: this is pressed now; comes back when the game reads the controllers the next time
inline void Driver__Give(const Keys& k) { Driver__Give(k.buttons, k.x, k.y); }
extern std::vector<Keys> gGiven;            // all that was given since the start, in retraces
long long Driver__Given();                  // how many retraces that are
std::vector<Keys> Driver__Since(long long start);   // what was given after the first `start` retraces
// In a process that has just been divided from another one: opens the files again, so that both read from places of their own.
void Driver__OwnFiles();
