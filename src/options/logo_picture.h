#pragma once
// The logo of the title screen with four times the dots, made of the console's own while the program runs (enlarger/enlarger.h): nothing of it is in a file of ours.
#include "painting.h"

namespace logo {
constexpr int kWidth = 512, kHeight = 256;
// Of what the disc has, from the top row on. It takes some seconds, on a thread or two.
painting::Picture Make(const std::vector<painting::Dot>& console);
}
