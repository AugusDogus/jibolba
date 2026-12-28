#pragma once
// Pictures of keys and buttons, drawn by lines and circles: nothing of them is from a file. Only the sign takes the console's picture out of the game's memory.
#include "hints.h"
struct HostPicture;

namespace hints {
// A picture of the button with this name on a device of this family. Always the same one for the same name; it stays valid. 0: there is none.
const HostPicture* PictureOf(Family family, const std::string& name);
const HostPicture* PictureOfKeys(const std::string (&names)[4]);        // four keys in the places of the arrow keys: up, left, down, right
// The sign that Jibolba has a hint, with this button on its stone in place of the console's X. `tiles`: the console's picture, 128 by 64 dots as GX_TF_RGBA8.
const HostPicture* PictureOfSign(const HostPicture* button, const unsigned char* tiles);
}
