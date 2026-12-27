// The ports of input.h behind the game's PADRead.
#include "input.h"
#include "options/hints.h"
#include "options/options.h"
#include "sdk/pad.h"
#include <stdlib.h>

namespace {
// input::Control counts the buttons in the order of the bits in PadState::button, which leaves out bit 7.
unsigned PadButtons(unsigned buttons)
{
    static_assert(input::kLeft == 0 && input::kL == 6 && input::kA == 7 && input::kStart == 11);
    return (buttons & 0x7F) | (buttons & 0xF80) << 1;
}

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
    for (char c : name) if ((unsigned char)c >= 0x80) return Key(kControlOf[control]);
    return name;
}
}

void input::Connect()
{
    static_assert((int)input::kPorts == (int)InputTape::kPorts);
    gPadSource = [](PadState* pads) {
        Port ports[kPorts];
        Read(ports);
        for (int i = 0; i < kPorts; i++) {
            const Port& p = ports[i];
            pads[i] = PadState();
            if (!p.connected) { pads[i].error = -1; continue; }
            pads[i].button = PadButtons(p.buttons);
            pads[i].stickX = p.stickX;
            pads[i].stickY = p.stickY;
            pads[i].cStickX = p.cX;
            pads[i].cStickY = p.cY;
            pads[i].triggerL = p.triggerL;
            pads[i].triggerR = p.triggerR;
        }
        hints::PressPause(pads);
    };
    gPadMotors = SetMotors;
    hints::Use({ FamilyOf, NameFor, Lost, [](int player) { return player == KeyboardPort(); } });
    options::Provide("keyboard", [](const char* player) { SetKeyboardPort(atoi(player) - 1); });
}
