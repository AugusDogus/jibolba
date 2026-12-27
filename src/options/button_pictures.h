#pragma once
// Pictures of keys and buttons, drawn by lines and circles: nothing of them is from a file.
#include "hints.h"
struct HostPicture;

namespace hints {
// A picture of the button with this name on a device of this family. Always the same one for the same name; it stays valid. 0: there is none.
const HostPicture* PictureOf(Family family, const std::string& name);
const HostPicture* PictureOfKeys(const std::string (&names)[4]);        // four keys in the places of the arrow keys: up, left, down, right
}
