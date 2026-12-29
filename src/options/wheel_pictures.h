#pragma once
// The pictures of the main menu as a list: the wheel of stones stands at the left edge, and the stones of the entries come out from under its frame, one below the
// other. All of them are made of the console's own while the program runs, as those of ring_pictures.h: nothing of them is in a file of ours.
//
// Places are in units of a screen that is 480 high, and x begins at the LEFT EDGE OF THE PICTURE, whatever its shape is.
#include "painting.h"

namespace wheel {
using painting::Area;
using painting::Dot;
using painting::Picture;
constexpr int kEntries = 6;
constexpr int kPaintingSize = 512, kStoneWidth = 256, kStoneHeight = 64, kLogoWidth = 512, kLogoHeight = 256, kCrystalSize = 256;

// What the disc has, from the top row on
struct Console {
    std::vector<Dot> painting;                          // both halves side by side
    std::vector<Dot> stones[3][2];                      // blue, purple, red; normal and lit
    std::vector<Dot> crystal, logo;
};

struct Pictures {
    int width;                                          // of the whole picture that they are made for
    Picture wheel, frame;                               // from behind to the front: wheel, stones, frame
    Picture stones[kEntries];                           // two in one: the upper half is the normal one, the lower half the lit one, which reaches kPush further out
    Picture crystal, logo;                              // without a place
};

constexpr float kPush = 14, kRowHeight = 52, kMiddle = 232;     // kMiddle: of the wheel and the list
constexpr float kCrystalWidth = 248.8f;

struct Place { float x, y; };
Pictures Make(const Console& console, int width);
Place MiddleOfWheel(int width);
Area StoneArea(int entry, int width);                   // of one half of Pictures::stones
Place TextPlace(int entry, int width);                  // where the text begins, and its middle, while the entry is not lit
Area LogoArea(int width);
float AngleTo(int entry, int width);                    // from the middle of the wheel to the entry as the crystal shows it, clockwise from the right, in degrees
bool IsAtStone(int entry, bool lit, float x, float y, int width);
}
