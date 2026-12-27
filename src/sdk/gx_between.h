#pragma once
// The picture between two pictures of the game (include/port/between.h). The game's commands are kept instead of drawn; at the end of the picture they are sent twice,
// first with the halfway places written over the real ones, which have the same length, and then as they were.

namespace gx_between {
// Between two pictures of the game, with no picture of Aurora open: from now on the game's commands are kept.
void Begin();
// The game has drawn its picture. Returns whether there is one in between: not after a jump of the camera, not in the first picture, not if nothing has moved.
bool End();
void SendBetween();             // each into an open picture of gx_main, first this one if End said so
void SendReal();
void Forget();                  // the game's next picture is a first one
}
