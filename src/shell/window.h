#pragma once
// The window that shows the pictures, and what the system says about it. Everything here belongs to the first thread of the program, on the stack that the
// system gave it (Threads__OnHostStack). No type of SDL or Aurora is needed to include this file.
#include "sdk/gx_main.h"
#include <string>
union SDL_Event;

namespace window {
bool Open(const gx_main::Settings& settings);       // false: no usable graphics card; the reason is on stderr
void Close();

void SetFullScreen(bool on);
bool IsFullScreen();
void SetShape(float aspect);                        // width : height of the pictures. At the next Update a window with a frame takes this shape, so that it has no bars
void OnFullScreen(void (*function)(bool on));       // the player has switched with F11 or Alt+Enter: for the settings

// Handles what the system has to say. pace.h calls it before each retrace, and now and then while the game loads.
void Update();
void OnEvent(void (*function)(const SDL_Event& event));     // every event, for controllers, keyboard and touch
void OnQuit(void (*function)());                    // the player closes the window or the system ends the program. The function must not return

// The game stands still while nobody can see it: the window is minimized or hidden, or a phone or a console has put the program into the background.
// A window that is only covered by others goes on.
bool IsResting();
void Rest();                                        // waits, with Update, until the window can be seen again
void OnRest(void (*function)(bool rests));          // for the sound device and the motors

// For tests: does something to the window as the player or the system would. "hide+1500+show" waits 1500 ms in between, also while the game rests. false: there is
// something else in it than full-screen (the key), minimize, restore, hide, show, background, foreground (as a phone tells it), close, touch (a finger comes down on
// the left), 800x600 (any size) and numbers.
bool Act(const std::string& what);
}
