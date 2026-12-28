#include "input.h"
#include "exits.h"
#include "game/functions.h"
#include "game/avatar.h"
#include "game/avatar_modes.h"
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

bool InPlay() { return gWorld && (AppState*)gWorld == gGame->state && gWorld->players[0]; }

void Scenes(int reading);

// Written for the review of the folder `avatar`. From the middle of a run of 3,000 on it also plays the cutscenes of the level, in which the
// guise changes too. Left out: the jaguar, whose player model only its own levels load.
void Tour(int reading)
{
    enum { kFirst = 180, kEvery = 45, kScenes = 1500 };       // not while the scripts of the level are still starting
    PadState& pad = sPads[0];
    if (reading % 15 == 0) {
        pad.stickX = Stick();
        pad.stickY = Stick();
        pad.cStickX = Stick();
        pad.cStickY = Stick();
        pad.button = 0;
        for (int n = Next() % 4; n > 0; n--) {
            int bit = Next() % 11;                              // cross, Z, R, L, A, B, X, Y
            pad.button |= bit < 7 ? 1 << bit : 1 << (bit + 1);
        }
        pad.triggerL = pad.button & 0x40 ? 255 : 0;
    }
    if (reading >= kScenes) Scenes(reading);
    if (reading < kFirst || reading % kEvery || !InPlay()) return;
    CAvatar* tak = gWorld->players[0];
    if (tak->mode >= AVATAR_MODE_NONE) return;
    AvatarInventory* inv = tak->inventory;
    tak->powerLevel = 8;
    tak->health = tak->maxHealth;
    AvatarInventory__AddJuju(inv, 1, 2000.0f);
    static const int guises[] = { AVATAR_ITEM_BEAR, AVATAR_ITEM_SQUIRREL, AVATAR_ITEM_FROG, AVATAR_ITEM_BOAR, AVATAR_ITEM_CHICKEN_SUIT, AVATAR_ITEM_GUARDIAN };
    AvatarModeRoam* roam = (AvatarModeRoam*)tak->modes[AVATAR_MODE_ROAM];
    int what = Next() % 16;
    if (tak->mode == AVATAR_MODE_IDLE && what < 15) what = 0;       // a cutscene moves him: only guises and deaths
    printf("tour %d: %d, mode %d\n", reading, what, tak->mode);
    switch (what) {
    case 0: case 1: case 2: case 3:
        if (inv->guise) AvatarInventory__UseItem(inv, inv->guise, 0, 1.0f);
        else {
            static const int models[] = { 8, 9, 10, 11, 1, 12 };
            for (int t = 0; t < 8; t++) {
                int g = Next() % 6;
                AvatarGuiseModel& m = tak->guises.models[models[g]];
                if (!m.loaded) AvatarGuises__Load(&tak->guises, models[g]);
                if (!m.model || !m.model->threads[0] || !m.model->animations) continue;
                AvatarInventory__AddItem(inv, guises[g], 0, 1.0f);
                break;
            }
        }
        break;
    case 4: AvatarInventory__AddItem(inv, AVATAR_ITEM_BOLAS, 0, 1.0f); tak->heldWeapon = Next() % 2; break;
    case 5: gGame->guise = Next() % 5; if (gGame->guise == SPIRIT_JAGUAR) gGame->guise = 0; break;
    case 6: if (tak->mode == AVATAR_MODE_ROAM && roam->flea.hasFlea) roam->StartFlea(); break;
    case 7: { Vec3f to = tak->CActor::pos; to.x += Next() % 5; to.z += 2.0f; CAvatar__JumpToAboveBoth(tak, to, 2.0f); break; }
    case 8: {
        static const int kinds[] = { 0x44, 0x4D, 15, 3, 60 };
        Vec3f from = tak->CActor::pos, ahead(0.0f, 0.0f, 1.0f);
        S32 result = 0;
        int speed = Next() % 10, kind = kinds[Next() % 5];
        tak->CurrentMode()->Hit(from, ahead, speed, 0.05f, kind, -1, &result);
        break;
    }
    case 9: CAvatar__SetUpdraft(tak, 1.0f, 0.5f, 6.0f, &tak->CActor::pos); break;
    case 10: CAvatar__SetUpdraft(tak, -1.0f, 0.0f, 0.0f, &tak->CActor::pos); break;
    case 11: AvatarInventory__AddItem(inv, AVATAR_ITEM_MANA_MANIA, 0, 3.0f); break;
    case 12: CAvatar__Say(tak, (char*)"hit_grunt", 1.0f); PlayIdleVoiceOver(tak, 0); break;
    case 13: tak->HandleEvent(EVENT_TO_AVATARS | 0x57, 0, 0); break;
    case 14: AvatarInventory__TurnWheel(inv, 1); tak->boardMode.board.adrenaline = 1.0f; break;
    case 15: if (Next() % 3 == 0) CAvatar__Kill(tak, 1); else AvatarModeRoam__DrawDebug(roam); break;
    }
}

// Called by the thread of the game that reads the controllers, while its first thread waits for the retrace.
void Scenes(int reading)
{
    enum { kFirst = 120, kLongest = 900, kBetween = 60 };
    static int started = -kLongest, ended;
    static U32 next = sSeed;
    if (reading < kFirst || !InPlay()) { ended = reading; return; }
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
    // The one that belongs to no level comes first: Tak gets a new power (CAvatar__RaisePowerLevel). Most levels do not have its emitters.
    // Not in the Dinky games, which give no power: at its end Tak listens, an animation that his model there does not have. The console crashes too.
    static bool first = strncasecmp(CWorld__GetLevelDir(gWorld), "d_", 2) != 0;
    if (first) names.assign(1, "shamanlevel");
    else if (names.empty()) return;
    char name[32] = "";         // letter by letter, or MemorySanitizer takes what the library of the host has written for unwritten (cmake/msan_ignore.txt)
    const std::string& chosen = names[first ? 0 : next++ % names.size()];
    first = false;
    for (size_t i = 0; i < chosen.size() && i < sizeof name - 1; i++) name[i] = chosen[i];
    printf("scene %d: %s\n", reading, name);
    CutscenePlayer__Play(player, name, 0, 0, 1);
}
}

// The death by a hit takes its natural way: the animation, then CAvatar__Die in the update of the avatar.
void Deaths(int reading)
{
    enum { kFirst = 300, kEvery = 240 };
    Walk(reading);
    if (reading < kFirst || reading % kEvery || !InPlay()) return;
    CAvatar* tak = gWorld->players[0];
    if (tak->mode >= AVATAR_MODE_NONE) return;
    Vec3f from = tak->CActor::pos, ahead(0.0f, 0.0f, 1.0f);
    S32 result = 0;
    tak->CurrentMode()->Hit(from, ahead, 1.0f, 100.0f, 3, -1, &result);
    printf("death %d: mode %d, health %g\n", reading, tak->mode, tak->health);
}

InputKind Input__Kind(const char* name)
{
    return !strcmp(name, "idle") ? INPUT_IDLE : !strcmp(name, "random") ? INPUT_RANDOM : !strcmp(name, "walk") ? INPUT_WALK :
        !strcmp(name, "mash") ? INPUT_MASH : !strcmp(name, "scenes") ? INPUT_SCENES : !strcmp(name, "tour") ? INPUT_TOUR : !strcmp(name, "deaths") ? INPUT_DEATHS :
        !strcmp(name, "exits") ? INPUT_EXITS : !strcmp(name, "triggers") ? INPUT_TRIGGERS : !strcmp(name, "look") ? INPUT_LOOK : INPUT_NONE;
}

void Input__Begin(InputKind kind, U32 seed)
{
    sKind = kind;
    sSeed = seed;
    Pads__SetIdle(sPads);
}

void Input__Look(PadLook* looks)
{
    static U32 seed = 1;            // of its own, so that the tour is the one without a mouse
    static int left;
    static PadLook now;
    auto next = [] { seed = seed * 1103515245u + 12345u; return (int)(seed >> 16 & 0x7FFF); };
    if (!left--) {
        const int kind = next() % 4, most = kind == 0 ? 0 : kind == 1 ? 40 : kind == 2 ? 300 : 3000;        // up to 16 degrees in a reading
        left = kind == 0 ? 60 + next() % 120 : 4 + next() % 40;
        now.right = (S16)(most ? next() % (2 * most + 1) - most : 0);
        now.up = (S16)(most ? (next() % (2 * most + 1) - most) / 3 : 0);
    }
    for (int i = 0; i < InputTape::kPorts; i++) looks[i] = PadLook();
    if (sKind == INPUT_LOOK) looks[0] = now;
}

void Input__Read(PadState* pads)
{
    static int reading;
    if (sKind == INPUT_RANDOM) Wander(reading);
    else if (sKind == INPUT_WALK) Walk(reading);
    else if (sKind == INPUT_MASH) Mash(reading);
    else if (sKind == INPUT_TOUR || sKind == INPUT_LOOK) Tour(reading);
    else if (sKind == INPUT_DEATHS) Deaths(reading);
    else if (sKind == INPUT_SCENES) Scenes(reading);
    else if (sKind == INPUT_EXITS || sKind == INPUT_TRIGGERS) Exits__Step(reading, sPads[0], sKind == INPUT_TRIGGERS);
    reading++;
    memcpy(pads, sPads, sizeof sPads);
}
