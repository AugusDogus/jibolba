#pragma once
#include <vector>
// The picture between two pictures of the game (include/port/between.h). The game's commands are kept instead of drawn; at the end of the picture they are sent twice,
// first with the halfway places written over the real ones, which have the same length, and then as they were.

namespace gx_between {
// Between two pictures of the game, with no picture of Aurora open: from now on the game's commands are kept.
void Begin();
// The game has drawn its picture. Returns whether there is one in between: not after a jump of the camera, not in the first picture, not if nothing has moved.
bool End();
void SendBetween();             // each into an open picture of gx_main, first this one if End said so
void SendReal();
bool InverseView(const float* camera, float* eye);  // row vectors, as for Between__Bones
void Forget();                  // the game's next picture is a first one

// For tests: the quads that the last picture had on the screen, in the game's picture and in the one before it. `window`: the outermost item that a quad lies on, or 0.
struct Watched { int id; const void* window; float real[12], between[12]; };
void Watch();                   // from now on they are kept
const std::vector<Watched>& ScreenQuads();
}
