#include "exits.h"
#include "game/functions.h"
#include "game/actor_mgr.h"
#include "game/avatar.h"
#include "game/avatar_modes.h"
#include "game/cutscene.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/level_script.h"
#include "game/menu.h"
#include "game/script.h"
#include "game/trigger_box.h"
#include "game/world.h"
#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <vector>

namespace {
enum StepKind {
    BOX,        // Tak is put into this trigger box, which is switched on, as at the end of the way through the level
    TAKE,       // Tak is put to this thing, which he picks up
    SWITCH_ON,  // the actor gets the event that the script of the level sends when all is done that the exit asks for
    ENTRY,      // the script of the level goes on at this entry, as after the event that leads there; `last`: only when Tak comes there for the first or second time
    AT_ENTRY,   // waits until the script of the level has come to this entry
    WAIT,       // so many retraces, and then until the player has control again
    EVENT,      // the script of the level gets this event
    NOT_HERE,   // "triggers" leaves this box out: Tak cannot come there at that time
    HIDE,       // the actors of this name with a number behind it, from `number` to `last`, are hidden, as if they had been beaten
    REMOVE,     // the actor is removed, and those who wait for its death hear of it
    PIECES,     // so many pieces of the rift have been found
    QUIT        // the way back to the Dinky Temple or the title
};
struct Step { const char* level; StepKind kind; const char* name; int number, last; };

// How each level ends, from the scripts of the levels (tests/routes/read_scripts.py). A level that is not here is left by QUIT.
const Step kSteps[] = {
#include "exits.inc"
};

// Copied letter by letter: MemorySanitizer takes what the library of the host has written for unwritten (cmake/msan_ignore.txt).
struct Name {
    char text[64];
    Name(const char* from = "") { for (size_t i = 0; i < sizeof text; i++) { text[i] = i + 1 < sizeof text ? *from : 0; if (*from) from++; } }
    bool operator<(const Name& other) const { return strcmp(text, other.text) < 0; }
};

int sLevel = -1, sNext, sSince, sFree, sFirst = -1, sLeft;
size_t sBox;
Vec3f sHoldAt;
Name sHoldTo;
int sHoldUntil;
int sVisits[LEVEL_PNRIFT3 + 1];
std::vector<Name> sBoxes;

int ScriptEntry()
{
    const ts_Thread* t = gWorld->script ? (const ts_Thread*)gWorld->script->script.threads[TS_THREAD_AI] : 0;
    return t ? t->label >> 8 : -1;
}

CTriggerBox* FindBox(const char* name)
{
    for (ActorListNode* n = gActorMgr->all.head; n; n = n->next)
        if (IsType(n->actor, kClass_TriggerBox) && !strcasecmp(n->actor->ts->Name(), name)) return (CTriggerBox*)(CActor*)n->actor;
    return 0;
}

// For a moment he stays there, also in the air, until the camera has come after him, which wakes the box up, and the box has seen him.
void PutTo(CSimple* what, CAvatar* tak, int reading)
{
    Vec3f at = what->obbCenter;
    sHoldAt = at;
    sHoldTo = what->ts->Name();
    sHoldUntil = reading + 60;
    CAvatar__PlaceAt(tak, &at, tak->yaw);
}

// The boxes that wait for the avatar, but for those that kill him and the check points
void ListBoxes()
{
    sBoxes.clear();
    sBox = 0;
    for (ActorListNode* n = gActorMgr->all.head; n; n = n->next) {
        if (!IsType(n->actor, kClass_TriggerBox)) continue;
        CTriggerBox* box = (CTriggerBox*)(CActor*)n->actor;
        if (!box->ts || !(box->flags & kTriggerAvatar) || !strcasecmp(box->name, "fall to death") || CTriggerBox__GetKind(box) == kTriggerKindCheckPoint) continue;
        bool here = true;
        for (const Step& s : kSteps) if (s.kind == NOT_HERE && !strcasecmp(s.level, gLevels[gWorld->setup->level].name) && !strcasecmp(s.name, box->ts->Name())) here = false;
        if (here) sBoxes.push_back(box->ts->Name());
    }
    std::sort(sBoxes.begin(), sBoxes.end());
}

void Do(const Step& s, CAvatar* tak, int reading)
{
    switch (s.kind) {
    case BOX:
        if (CTriggerBox* box = FindBox(s.name)) {
            if (!box->enabled) { box->enabled = 1; CSimple__UpdateCollisionMask(box); }
            PutTo(box, tak, reading);
        } else printf("exits: no box %s\n", s.name);
        break;
    case TAKE: if (CSimple* a = CActorMgr__FindSimpleByName(s.name)) PutTo(a, tak, reading); else printf("exits: no actor %s\n", s.name); break;
    case SWITCH_ON:
        if (CSimple* a = CActorMgr__FindSimpleByName(s.name)) CEventDispatcher__SendTo(&gEvents, EVENT_TO_ACTORS | EVENT_GO, 0, 0, a);
        else printf("exits: no actor %s\n", s.name);
        break;
    case ENTRY: ts_StartScript(&gWorld->script->script, TS_THREAD_AI, s.number << 8, 1); break;
    case EVENT: { static int data[2]; data[0] = s.last; CEventDispatcher__Send(&gEvents, EVENT_TO_LEVEL | s.number, data, tak, 0); break; }
    case HIDE:
        for (int i = s.number; i <= s.last; i++) {
            char number[64];
            snprintf(number, sizeof number, "%s%d", s.name, i);
            if (CSimple* a = CActorMgr__FindSimpleByName(Name(number).text)) a->Hide(1);
        }
        break;
    case REMOVE: if (CSimple* a = CActorMgr__FindSimpleByName(s.name)) CActor__MarkForDeath(a, 0.0f); else printf("exits: no actor %s\n", s.name); break;
    case PIECES: PersistentData__SetValue(&gGame->persistentData, "riftPieces", "", gWorld->setup->level, s.number); break;
    case WAIT: sSince = reading + s.number; break;
    case AT_ENTRY: case NOT_HERE: break;
    case QUIT: CWorld__QuitLevel(gWorld); break;
    }
}
}

const char* Exits__NotLeft() { return sFirst < 0 || sFirst == LEVEL_INTRO || sLeft ? "" : gLevels[sFirst].name; }
bool Exits__Done(int reading) { return sFirst == LEVEL_INTRO || (sLeft && reading > sLeft + 900); }

// Called by the thread of the game that reads the controllers, while its first thread waits for the retrace.
void Exits__Step(int reading, PadState& pad, bool allTriggers)
{
    enum { kFirst = 120, kLongScene = 700, kBetween = 70 };
    pad.button = 0;
    pad.cStickX = 0;
    if (!gWorld || (AppState*)gWorld != gGame->state || !gWorld->players[0]) { sSince = reading; return; }
    const int level = gWorld->setup->level;
    if (level != sLevel) {
        if (sFirst < 0) sFirst = level; else if (!sLeft) sLeft = reading;
        printf("exits %d: now in %s\n", reading, gLevels[level].name);
        sLevel = level;
        sVisits[level]++;
        sHoldUntil = 0;
        sNext = 0;
        sSince = reading + kFirst - kBetween;
        ListBoxes();
        if (!allTriggers) sBoxes.clear();
    }
    CAvatar* tak = gWorld->players[0];
    if (tak->health > 0.0f) tak->health = tak->maxHealth;          // he only stands there, also in fights
    // While a scene, a menu or a change of the level goes on, a menu is closed, and what takes long is left out, as by the player.
    const bool scene = ((CutscenePlayer*)gGame->cutscenePlayer)->flags & CUTSCENE_RUNNING;
    if (scene || gWorld->leaving || gWorld->paused || gWorld->hud->messageOpen || !gWorld->playerControl || !tak->input->enabled) {
        const int waited = reading - sFree;
        if ((!scene || waited > kLongScene) && reading % 40 < 4) pad.button = 0x100;
        if (!scene && waited > 200) pad.cStickX = 100;             // the first level goes on when the player has turned the camera
        if (scene || gWorld->leaving || waited < 2 * kLongScene) { sSince = reading; return; }
    }
    sFree = reading;
    if (reading < sHoldUntil) {
        const CSimple* what = CActorMgr__FindSimpleByName(sHoldTo.text);
        const CTriggerBox* box = what && IsType(what, kClass_TriggerBox) ? (const CTriggerBox*)what : 0;
        if (!what || (box && (box->fired || box->occupied))) sHoldUntil = 0;
        else {
            tak->CActor::pos = sHoldAt;
            tak->OnMoved();
        }
    }
    if (reading < sSince + kBetween) return;
    sSince = reading;
    if (sBox < sBoxes.size()) {
        const char* name = sBoxes[sBox++].text;
        CTriggerBox* box = FindBox(name);
        if (!box || !box->enabled) return;
        printf("exits %d: box %s (%s)\n", reading, name, box->name);
        PutTo(box, tak, reading);
        return;
    }
    static const Step kQuit = { "", QUIT, "", 0, 0 };
    const Step* step = 0;
    int n = 0;
    for (const Step& s : kSteps) if (s.kind != NOT_HERE && !strcasecmp(s.level, gLevels[level].name) && (s.kind != ENTRY || !s.last || s.last == sVisits[level]) && n++ == sNext) step = &s;
    if (!step && n == 0 && sNext == 0) step = &kQuit;
    if (!step || (step->kind == AT_ENTRY && ScriptEntry() != step->number)) return;
    sNext++;
    printf("exits %d: step %d %s %d, script at %d, mode %d\n", reading, step->kind, step->name, step->number, ScriptEntry(), tak->mode);
    Do(*step, tak, reading);
}
