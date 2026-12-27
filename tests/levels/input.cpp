#include "input.h"
#include "game/functions.h"
#include "game/avatar.h"
#include "game/cutscene.h"
#include "game/game_mgr.h"
#include "game/world.h"
#include "sdk/dvd.h"
#include "sdk/pad.h"
#include <algorithm>
#include <ctype.h>
#include <stdio.h>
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

// Called by the thread of the game that reads the controllers, while its first thread waits for the retrace.
void Scenes(int reading)
{
    enum { kFirst = 120, kLongest = 900, kBetween = 60 };
    static int started = -kLongest, ended;
    static U32 next = sSeed;
    if (reading < kFirst || !gWorld || (AppState*)gWorld != gGame->state || !gWorld->players[0]) { ended = reading; return; }
    CutscenePlayer* player = (CutscenePlayer*)gGame->cutscenePlayer;
    if (player->flags & CUTSCENE_RUNNING) ended = reading;
    if (reading < started + kLongest && reading < ended + kBetween) return;
    std::string folder = std::string("data_gcn/cutscene/") + CWorld__GetLevelDir(gWorld) + "/";      // another one after a change of the level
    for (char& c : folder) c = tolower(c);
    std::vector<std::string> names;
    for (const std::string& file : Disc__Names())
        if (!file.compare(0, folder.size(), folder) && file.size() > 4 && !file.compare(file.size() - 4, 4, ".cut")) names.push_back(file.substr(folder.size(), file.size() - 4 - folder.size()));
    // The script of ANMLPZZL hides Pinz when this one starts. She is in the level only when the story has come that far; without her the game,
    // and the console, call a function of an actor at address 0.
    names.erase(std::remove(names.begin(), names.end(), "takrift"), names.end());
    started = ended = reading;
    if (names.empty()) return;
    const std::string& name = names[next++ % names.size()];
    printf("scene %d: %s\n", reading, name.c_str());
    CutscenePlayer__Play(player, name.c_str(), 0, 0, 1);
}
}

InputKind Input__Kind(const char* name)
{
    return !strcmp(name, "idle") ? INPUT_IDLE : !strcmp(name, "random") ? INPUT_RANDOM : !strcmp(name, "walk") ? INPUT_WALK :
        !strcmp(name, "mash") ? INPUT_MASH : !strcmp(name, "scenes") ? INPUT_SCENES : INPUT_NONE;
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
    else if (sKind == INPUT_SCENES) Scenes(reading);
    reading++;
    memcpy(pads, sPads, sizeof sPads);
}
