// The controller library.
#include "game/functions.h"
#include "pad.h"
#include "vi.h"

void (*gPadSource)(PadState* pads);
void (*gPadMotors)(unsigned ports);
static const InputTape* sPlayed;
static InputTape* sRecorded;

void Pad__Play(const InputTape* tape) { sPlayed = tape; }
void Pad__Record(InputTape* tape) { sRecorded = tape; }

extern "C" {
void PADInit() {}
void PADReset(U32) {}           // the console looks for a controller in these ports; here a source knows by itself what is there
int PADRead(PadState* pads)
{
    if (sPlayed) sPlayed->Read((U32)gRetraces, pads);
    else if (gPadSource) gPadSource(pads);
    else Pads__SetIdle(pads);
    if (sRecorded) sRecorded->Add((U32)gRetraces, pads);
    return 1;                   // which ports have a motor; the game does not look at it
}
void PADControlAllMotors(void* commands)
{
    enum { kRumble = 1 };       // 0 and 2 stop the motor
    unsigned ports = 0;
    for (int i = 0; i < InputTape::kPorts; i++) if (((const U32*)commands)[i] == kRumble) ports |= 1u << i;
    if (gPadMotors) gPadMotors(ports);
}
}
