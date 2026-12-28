#include "game_hints.h"
#include "options/options.h"
#include <string.h>

namespace {
hints::Family FamilyOf(int player)
{
    static const hints::Family kFamilies[] = { hints::kConsole, hints::kKeyboard, hints::kXbox, hints::kPlayStation, hints::kNintendo };       // in the order of input::Style
    return kFamilies[input::StyleOf(player)];
}
}

std::string GameHints__Name(int player, hints::Control control, bool inPlay)
{
    using namespace input;
    static const Control kControlOf[] = { kA, kB, kX, kY, kL, kR, kZ, kStart, kUp, kLeft, kDown, kRight, kStickUp, kStickLeft, kStickDown, kStickRight, kCUp, kCLeft, kCDown, kCRight };
    static_assert(sizeof(kControlOf) / sizeof(kControlOf[0]) == hints::kControls);
    const Control button = kControlOf[control];
    // Neither the pictures nor the game's font have Cyrillic letters, for example. A keyboard with those has the letters of the US one as well.
    for (const bool us : { false, true }) {
        const std::string name = inPlay ? NameIn(player, button, PlaceToPlay(), us) : Name(player, button, us);
        bool isPlain = true;
        for (char c : name) isPlain = isPlain && (unsigned char)c < 0x80;
        if (isPlain) return name;
    }
    return "";
}

void GameHints__Start()
{
    hints::Use({ FamilyOf, GameHints__Name, input::Lost, [](int player) { return player == input::KeyboardPort(); }, [] { return strcmp(options::Get("mouse_speed"), "off") != 0; } });
}
