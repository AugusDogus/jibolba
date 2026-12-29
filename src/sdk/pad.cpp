// The controller library.
#include "game/functions.h"
#include "pad.h"
#include "port/host_words.h"
#include "port/main_menu_ring.h"
#include "port/main_menu_wheel.h"
#include "vi.h"
#include <string.h>

void (*gPadSource)(PadState* pads);
void (*gLookSource)(PadLook* looks);
void (*gPointSource)(PadPoint* point);
void (*gPadMotors)(unsigned ports);
static const InputTape* sPlayed;
static InputTape* sRecorded;
static S32 sLooks[InputTape::kPorts][2];        // since the game has taken them
static PadPoint sPoint;                         // the same
static int sReadings;
enum { kOldAfter = 8 };                         // readings: the game takes them at every second one. After a longer break, as for the loading of a level, they are of no use

void Pad__Play(const InputTape* tape)
{
    sPlayed = tape;
    if (!tape) return;
    gHostPauseOrder = tape->hasHostPauseOrder;
    gHostMainMenu = tape->hasHostMainMenu;
    MainMenuWheel__Want(tape->hasListMenu);
}
void Pad__Record(InputTape* tape) { sRecorded = tape; }

extern "C" {
void PADInit() {}
void PADReset(U32) {}           // the console looks for a controller in these ports; here a source knows by itself what is there
PadPoint gPadPoint;
static void AddPoint(const PadPoint& next)
{
    const bool stays = sPoint.did & PadPoint::kClicked;             // where the click was
    const U8 did = (sPoint.did & ~PadPoint::kHeld) | next.did;
    if (next.did && !stays) sPoint = next;
    sPoint.did = did;
}
int PADRead(PadState* pads)
{
    PadLook looks[InputTape::kPorts] = {};
    PadPoint point = {};
    if (sPlayed) sPlayed->Read((U32)gRetraces, pads, looks, &point);
    else if (gPadSource) gPadSource(pads);
    else Pads__SetIdle(pads);
    if (!sPlayed && gPadSource && gLookSource) gLookSource(looks);
    if (!sPlayed && gPadSource && gPointSource) gPointSource(&point);
    if (sRecorded) {
        if (sRecorded->records.empty()) sRecorded->hasListMenu = MainMenuWheel__IsSet();
        sRecorded->Add((U32)gRetraces, pads, looks, &point);
        sRecorded->hasHostPauseOrder |= gHostPauseOrderSeen;
        sRecorded->hasHostMainMenu |= gHostMainMenuSeen;
    }
    sReadings++;
    AddPoint(point);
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
    if (sReadings > kOldAfter) {
        memset(sLooks, 0, sizeof sLooks);
        sPoint = PadPoint();
    }
    memcpy(gPadLooks, sLooks, sizeof sLooks);
    memset(sLooks, 0, sizeof sLooks);
    gPadPoint = sPoint;
    sPoint = PadPoint();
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
