#pragma once
// When the screen takes the pictures. SDL says how often it does so, but not when, so each system is asked in its own way: on Wayland the desktop tells of each picture when it was
// seen, on Windows it says when its last refresh was. Elsewhere nothing is known, and the pictures come without looking at the screen.
struct SDL_Window;

namespace screen {
void Watch(SDL_Window* window);         // from now on; 0: no more
void BeforePicture();                   // on the drawing thread, right before each picture is handed over
struct Refresh { long long time, period; };     // nanoseconds of the steady clock. period 0: the screen waits for the pictures, as with adaptive sync
bool Last(Refresh* out);                // false: there was no other one since the last call
struct Counts { long long seen, unseen; };      // pictures; those that another one replaced before the screen took them. Both 0 where no one tells
Counts Read();
}
