// The ports of input.h behind the game's PADRead.
#include "input.h"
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
    };
    gPadMotors = SetMotors;
    options::Provide("keyboard", [](const char* player) { SetKeyboardPort(atoi(player) - 1); });
}
