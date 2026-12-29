#pragma once
// The pictures of the player's main menu, in which six entries have equal places around the ring of stones. All of them are made of the console's own while the
// program runs: nothing of them is in a file of ours.
//
// The console's painting has places for five entries. Here its left half, with whole curved stones, stands on both sides of the ring, stones from its right edge
// go on to the edges of a wide picture, and the frame of the ring is a picture of its own that lies over the ends of the entries. Places are on a screen of
// 640 x 480, which is the middle of a wider picture. Only numbers go in and out, so this can work on any thread.
#include <vector>

namespace ring {
enum Row { kUpper, kMiddle, kLower, kRows };
constexpr int kPaintingWidth = 512, kPaintingHeight = 512, kStoneWidth = 256, kStoneHeight = 64;

struct Dot { float r, g, b, a; };                       // the colour is not multiplied by the alpha

// What the disc has, from the top row on: the painting, both halves side by side, and the stones of the entries, first the normal one, then the lit one.
struct Console {
    std::vector<Dot> painting;
    std::vector<Dot> blue[2], purple[2], red[2];
};

struct Area { float left, top, width, height; };

struct Picture {
    Area area;
    int width, height, levels;                          // the levels stand one behind the other, each half as wide and high
    std::vector<unsigned char> dots;                    // RGBA
};

struct Pictures {
    int width;                                          // of the whole picture that they are made for, in units
    Picture wall, frame;                                // from behind to the front: wall, stones, frame
    Picture stones[kRows][2];                           // on the left; those on the right are their mirror images around kAxis
};

constexpr float kAxis = 324;                               // the middle of the ring is not that of the screen
constexpr int kNarrowest = 640;

Pictures Make(const Console& console, int width);       // width: an even number of units
float EndOfStone(Row row);                              // at the ring, on the left
bool IsAtStone(Row row, bool right, float x, float y);  // whether an entry is seen there, however wide the picture is
}
