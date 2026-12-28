// The controller library.
#include "game/functions.h"
#include "pad.h"
#include "vi.h"
#include <string.h>

void (*gPadSource)(PadState* pads);
void (*gLookSource)(PadLook* looks);
void (*gPadMotors)(unsigned ports);
static const InputTape* sPlayed;
static InputTape* sRecorded;
static S32 sLooks[InputTape::kPorts][2];        // since the game has taken them
static int sReadings;
enum { kOldAfter = 8 };                         // readings: the game takes them at every second one. After a longer break, as for the loading of a level, they are of no use

void Pad__Play(const InputTape* tape) { sPlayed = tape; }
void Pad__Record(InputTape* tape) { sRecorded = tape; }

extern "C" {
void PADInit() {}
void PADReset(U32) {}           // the console looks for a controller in these ports; here a source knows by itself what is there
int PADRead(PadState* pads)
{
    PadLook looks[InputTape::kPorts] = {};
    if (sPlayed) sPlayed->Read((U32)gRetraces, pads, looks);
    else if (gPadSource) gPadSource(pads);
    else Pads__SetIdle(pads);
    if (!sPlayed && gPadSource && gLookSource) gLookSource(looks);
    if (sRecorded) sRecorded->Add((U32)gRetraces, pads, looks);
    sReadings++;
    for (int i = 0; i < InputTape::kPorts; i++) {
        sLooks[i][0] += looks[i].right;
        sLooks[i][1] += looks[i].up;
    }
    return 1;                   // which ports have a motor; the game does not look at it
}
S32 gPadLooks[4][2];
void Pad__TakeLooks()
{
    static_assert(sizeof gPadLooks == sizeof sLooks);
    if (sReadings > kOldAfter) memset(sLooks, 0, sizeof sLooks);
    memcpy(gPadLooks, sLooks, sizeof sLooks);
    memset(sLooks, 0, sizeof sLooks);
    sReadings = 0;
}
void PADControlAllMotors(void* commands)
{
    enum { kRumble = 1 };       // 0 and 2 stop the motor
    unsigned ports = 0;
    for (int i = 0; i < InputTape::kPorts; i++) if (((const U32*)commands)[i] == kRumble) ports |= 1u << i;
    if (gPadMotors) gPadMotors(ports);
}
}
