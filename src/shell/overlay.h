#pragma once
// What the port draws over the game's picture, in the window's own size: the number of pictures a second (the setting "show_fps")
// and the buttons for fingers (input.h).
namespace overlay {
void Start();
void Count(long long shown);        // a picture was shown, at this time in nanoseconds
void Draw();                        // into the open picture, before its end
}
