#pragma once
// Reads the disc image a little earlier than the game, on a thread of its own, and throws the bytes away: the system keeps them in memory, so the game does not wait for a disc or a drive that is
// busy or asleep. The game reads as before, in the same order and at the same moment of its clock.
#include "disc_image.h"
#include <vector>

namespace disc_ahead {
struct Part { long long offset, size; };
// `open` gives the image once more, because two threads cannot share one. `early`: what the game reads suddenly in the middle of playing, in the order of the disc.
void Start(std::unique_ptr<DiscImage> (*open)(), std::vector<Part> early);
void Want(Part part);       // soon
void Again();               // the early parts once more, for they may have been forgotten since. For after a level was loaded
}
