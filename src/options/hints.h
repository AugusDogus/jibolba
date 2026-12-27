#pragma once
// What the game shows of the device that a player holds: pictures of its keys or buttons in place of the console's, its names in "Press START", and a message, with
// a pause, when a controller was pulled out. Whoever has the devices says with Use what they are; without that the game shows what the console shows, as programs
// that are compared with it must.
//
// Pictures and texts change nothing in the course of the game. The pause does, so it is a press of START, which a tape has like any other.
#include <string>
struct PadState;

namespace hints {
enum Control { kA, kB, kX, kY, kL, kR, kZ, kStart, kUp, kLeft, kDown, kRight, kStickUp, kStickLeft, kStickDown, kStickRight, kControls };
enum Family { kConsole, kKeyboard, kXbox, kPlayStation, kNintendo };        // kConsole: what the game shows itself is right
struct Source {
    Family (*family)(int player);
    std::string (*name)(int player, Control control);       // in letters of ASCII: "Return", "Cross", "Left Trigger"
    unsigned (*lost)();                                     // the players whose controller was pulled out, as bits
    bool (*keyboard)(int player);                           // whether he can play on with the keyboard
};
void Use(const Source& source);

// For the reading of the controllers: presses START in it, once for each controller that is lost while a level runs. The game can be paused only at certain
// moments (not in a cutscene, for instance); it waits for one.
void PressPause(PadState* pads);

// For tests
int PicturesShown();                // how many of the game's pictures of buttons have been replaced
const char* Message();              // the message that is shown now, "" if there is none
}
