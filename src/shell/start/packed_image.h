#pragma once
// Reads the packed kinds of disc images (.rvz, .wia, .ciso, .gcz, .tgc) with the library nod, for gUnpackImage of src/sdk/disc_image.h.
#include "sdk/disc_image.h"

std::unique_ptr<DiscImage> PackedImage__Open(std::unique_ptr<DiscImage> file, std::string* problem);
