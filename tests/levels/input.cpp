#include "input.h"
#include "game/functions.h"
#include "game/avatar.h"
#include "game/world.h"
#include "sdk/pad.h"
#include <string.h>

namespace {
enum { kNoController = -1, kTransferFailed = -3, kFaceButtons = 8, kStart = 0x1000, kResetButtons = 0x1600 };
InputKind sKind;
U32 sSeed;
PadState sPads[InputTape::kPorts];
int Next() { sSeed = sSeed * 1103515245u + 12345u; return sSeed >> 16 & 0x7FFF; }
int Stick() { return Next() % 255 - 127; }

void Wander(int reading)
{
    PadState& pad = sPads[0];
    if (reading % 15) return;
    pad.stickX = Stick();
    pad.stickY = Stick();
    pad.button = Next() % 3 ? 0 : 1 << (kFaceButtons + Next() % 4);
}

void Walk(int reading)
{
    static int until;
    static Vec3f from;
    PadState& pad = sPads[0];
    CAvatar* tak = gWorld ? gWorld->players[0] : 0;
    bool stuck = false;
    if (tak && reading % 40 == 0) {
        Vec3f at = tak->CActor::pos;
        float x = at.x - from.x, z = at.z - from.z;
        stuck = !(x * x + z * z > 1.0f);        // also when a position is not a number
        from = at;
    }
    if (reading >= until || stuck) {
        // Eight directions, the stick fully pushed: the console's pads give about 72 on the diagonals.
        static const S8 kWays[8][2] = { { 0, 100 }, { 72, 72 }, { 100, 0 }, { 72, -72 }, { 0, -100 }, { -72, -72 }, { -100, 0 }, { -72, 72 } };
        const S8* way = kWays[Next() % 8];
        pad.stickX = way[0];
        pad.stickY = way[1];
        until = reading + 60 + Next() % 180;
    }
    if (reading % 10 == 0) pad.button = Next() % 3 ? 0 : 1 << (kFaceButtons + (Next() % 2 ? 0 : Next() % 4));
}

void Mash(int reading)
{
    for (int port = 0; port < 2; port++) {
        PadState& pad = sPads[port];
        if (reading % 200 == 0) pad.error = Next() % 8 ? 0 : Next() % 2 ? kNoController : kTransferFailed;
        if (reading % (2 + port)) continue;
        int what = Next() % 16;
        if (what < 6) pad.button ^= 1 << (kFaceButtons + Next() % 4);
        else if (what < 9) pad.button ^= 1 << Next() % 7;           // cross, Z, R, L
        else if (what == 9) pad.button = 0;
        else if (what == 10 && Next() % 6 == 0) pad.button |= kStart;
        else if (what == 11) pad.button &= ~kStart;
        else if (what == 12) pad.stickX = Stick(), pad.stickY = Stick();
        else if (what == 13) pad.cStickX = Stick(), pad.cStickY = Stick();
        else if (what == 14) pad.triggerL = Next(), pad.triggerR = Next();
        else pad.analogA = Next(), pad.analogB = Next();
        if ((pad.button & kResetButtons) == kResetButtons) pad.button &= ~kStart;       // held together they restart the console
    }
}
}

InputKind Input__Kind(const char* name)
{
    return !strcmp(name, "idle") ? INPUT_IDLE : !strcmp(name, "random") ? INPUT_RANDOM : !strcmp(name, "walk") ? INPUT_WALK :
        !strcmp(name, "mash") ? INPUT_MASH : INPUT_NONE;
}

void Input__Begin(InputKind kind, U32 seed)
{
    sKind = kind;
    sSeed = seed;
    Pads__SetIdle(sPads);
}

void Input__Read(PadState* pads)
{
    static int reading;
    if (sKind == INPUT_RANDOM) Wander(reading);
    else if (sKind == INPUT_WALK) Walk(reading);
    else if (sKind == INPUT_MASH) Mash(reading);
    reading++;
    memcpy(pads, sPads, sizeof sPads);
}
