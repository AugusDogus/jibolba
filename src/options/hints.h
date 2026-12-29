#pragma once
// What the game shows of the device that a player holds: pictures of its keys or buttons in place of the console's, its names in "Press START", and a message, with
// a pause, when a controller was pulled out. Whoever has the devices says with Use what they are; without that the game shows what the console shows, as programs
// that are compared with it must.
//
// Pictures and texts change nothing in the course of the game. The pause does, so it is a press of START, which a tape has like any other.
#include <string>
struct PadState;

struct DatabaseFile;

namespace hints {
enum Control { kA, kB, kX, kY, kL, kR, kZ, kStart, kUp, kLeft, kDown, kRight, kStickUp, kStickLeft, kStickDown, kStickRight,
    kLookUp, kLookLeft, kLookDown, kLookRight, kControls };
enum Family { kConsole, kKeyboard, kXbox, kPlayStation, kNintendo };        // kConsole: what the game shows itself is right
struct Source {
    Family (*family)(int player);
    // In letters of ASCII: "Return", "Cross", "Left Trigger", "Mouse Left". inPlay: what it is when the player goes on, and not now, in a menu
    std::string (*name)(int player, Control control, bool inPlay);
    unsigned (*lost)();                                     // the players whose controller was pulled out, as bits
    bool (*keyboard)(int player);                           // whether he can play on with the keyboard
    bool (*mouse)();                                        // whether a mouse turns the view of whoever has the keyboard
};
void Use(const Source& source);

// For the reading of the controllers: presses START in it, once for each controller that is lost while a level runs. The game can be paused only at certain
// moments (not in a cutscene, for instance); it waits for one.
void PressPause(PadState* pads);

// The texture of an image in a database, if that has one part. 0: there is none
int TextureOf(DatabaseFile* pictures, int image);

// For tests
int PicturesShown();                // how many of the game's pictures of buttons have been replaced
const char* Message();              // the message that is shown now, "" if there is none
const char* ButtonOnSign();         // the button on the sign that Jibolba has a hint, "" for the console's
}
