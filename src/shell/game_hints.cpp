#include "game_hints.h"
#include "input.h"
#include "options/hints.h"

namespace {
hints::Family FamilyOf(int player)
{
    static const hints::Family kFamilies[] = { hints::kConsole, hints::kKeyboard, hints::kXbox, hints::kPlayStation, hints::kNintendo };       // in the order of input::Style
    return kFamilies[input::StyleOf(player)];
}
std::string NameFor(int player, hints::Control control)
{
    using namespace input;
    static const Control kControlOf[hints::kControls] = { kA, kB, kX, kY, kL, kR, kZ, kStart, kUp, kLeft, kDown, kRight, kStickUp, kStickLeft, kStickDown, kStickRight };
    const std::string name = Name(player, kControlOf[control]);
    // Neither the pictures nor the game's font have Cyrillic letters, for example. A keyboard with those has the letters of the US one as well.
    for (char c : name) if ((unsigned char)c >= 0x80) return UsName(player, kControlOf[control]);
    return name;
}
}

void GameHints__Start() { hints::Use({ FamilyOf, NameFor, input::Lost, [](int player) { return player == input::KeyboardPort(); } }); }
