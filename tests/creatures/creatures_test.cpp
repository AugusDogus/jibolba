// The enemies and devices on ways that a level does not reach by itself: records of saved games, the list of drivers that a script gives to the
// catapults, plants that leave in another order than they came, and a swinging block that hits the avatar in each of its modes.
//   creatures_test IMAGE [LEVEL...]        exit code 0: all is good
#include "game/functions.h"
#include "game/actor_mgr.h"
#include "game/actor_types.h"
#include "game/avatar.h"
#include "game/devices.h"
#include "game/enemy.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/plant.h"
#include "game/effect.h"
#include "game/world.h"
#include "sdk/dvd.h"
#include <map>
#include <new>
#include <stdio.h>
#include <string.h>
#include <string>
#include <unistd.h>
#include <vector>

extern "C" S32 gSkipTitle;

namespace {
int gFailed, gChecks;
void Check(bool ok, const char* what, const char* who)
{
    gChecks++;
    if (ok) return;
    if (++gFailed <= 20) printf("FAILED: %s (%s)\n", what, who);
}

std::vector<CActor*> Actors()
{
    std::vector<CActor*> list;
    for (ActorListNode* n = gActorMgr->all.Next(0); n; n = gActorMgr->all.Next(n)) list.push_back(n->actor);
    return list;
}

// A word of a record, which has the console's order.
template <class T> T At(const std::vector<U32>& record, int offset)
{
    static_assert(sizeof(T) == 4);
    U32 word = CARD_WORD(record[offset / 4]);
    T v;
    memcpy(&v, &word, sizeof(v));
    return v;
}
U32 KeyInRecord(const CActor* actor) { return 0x80000000 | (actor->saveKey & SAVE_GAME_NUMBER_MASK); }

// Loading also takes the part of CActor back, which another test looks at: these five stay as they are.
struct KeepActor {
    CActor* actor;
    CActor* ignoreActor;
    S32 holdCount, deleteWhenUnlisted, dying, active;
    KeepActor(CActor* a) : actor(a), ignoreActor(a->ignoreActor), holdCount(a->holdCount), deleteWhenUnlisted(a->deleteWhenUnlisted), dying(a->dying), active(a->active) {}
    ~KeepActor()
    {
        actor->ignoreActor = ignoreActor;
        actor->holdCount = holdCount;
        actor->deleteWhenUnlisted = deleteWhenUnlisted;
        actor->dying = dying;
        actor->active = active;
    }
};
enum { kRoom = 0x100 };         // words behind a record

// The part of a class lies in front of that of its base. The numbers are places in the console's record.
void Enemy(CEnemy* e, CActor* other)
{
    const char* name = e->ts->Name();
    Check(CEnemy__GetRecordSize(e) == 0x210, "size of the record of an enemy", name);
    int size = e->GetSaveSize();
    int state = e->state;
    KeepActor keep(e);
    std::vector<U32> a(size / 4 + kRoom), b(a);
    e->health = 0.75f;
    e->hit.point.Set(1.0f, 2.0f, 3.0f);
    e->hit.by = other;
    e->stateFlags = 0x55;
    e->stateValue = 7.0f;
    e->busyUntil = 8.0f;
    e->aimDistSq = 9.0f;
    e->turnTime = 10.0f;
    e->swingRollRate = 11.0f;
    e->respawnTime = 12.0f;
    strcpy(e->patrolPath, "a path");
    e->state = ENEMY_STATE_ATTACK_ACTOR;
    e->partner = (CEnemy*)other;
    Check(e->SaveRestore(a.data(), 1) == size, "size that saving gives", name);
    Check(At<S32>(a, 0x04) == e->kind && At<F32>(a, 0x10) == 0.75f, "kind and health", name);
    Check(At<F32>(a, 0x70) == 12.0f && At<S32>(a, 0x78) == e->phasingState, "respawnTime and phasingState", name);
    Check(!strcmp((const char*)a.data() + 0x88, "a path") && At<F32>(a, 0xE0) == 11.0f, "patrolPath and swingRollRate", name);
    Check(At<S32>(a, 0xE8) == ENEMY_STATE_ATTACK_ACTOR && At<F32>(a, 0x108) == 7.0f && At<U32>(a, 0x10C) == KeyInRecord(other), "state and partner", name);
    Check(At<F32>(a, 0x128) == 8.0f && At<U32>(a, 0x134) == 0x55, "busyUntil and stateFlags", name);
    Check(At<F32>(a, 0x14C) == 9.0f && At<F32>(a, 0x164) == 10.0f, "aimDistSq and turnTime", name);
    Check(At<U32>(a, 0x168) == KeyInRecord(other) && At<F32>(a, 0x1A4) == 3.0f, "hit", name);
    e->health = 0.0f;
    e->partner = 0;
    e->hit.by = 0;
    e->hit.point.z = 0.0f;
    e->stateFlags = 0;
    e->turnTime = 0.0f;
    e->patrolPath[0] = 0;
    e->SaveRestore(a.data(), 0);
    Check(e->health == 0.75f && e->hit.point.z == 3.0f && e->stateFlags == 0x55 && e->turnTime == 10.0f && !strcmp(e->patrolPath, "a path"),
        "values that come back", name);
    Check(e->state == ENEMY_STATE_ATTACK_ACTOR && e->partner == other && e->hit.by == other, "actors that come back", name);
    Check(!e->helpers[0] && !e->helpers[2] && !e->loopSounds[0] && !e->loopSounds[1] && !e->eagle, "no pointers from the record", name);
    e->SaveRestore(b.data(), 1);
    Check(!memcmp(a.data(), b.data(), 0x1D8), "saved again gives the same", name);
    // As in a file of the console, whose word for the partner is an address there.
    U32 address = CARD_WORD(0x80417500u);          // the lowest one of an object there
    memcpy((char*)a.data() + 0x10C, &address, 4);
    e->SaveRestore(a.data(), 0);
    Check(!e->partner && e->state == ENEMY_STATE_IDLE, "without its partner an enemy is idle", name);
    e->state = state;
    e->statePhase = kPhaseStart;
    e->hit.by = 0;
}

void Trigger(CTriggerBox* t)
{
    const char* name = t->ts->Name();
    int size = t->GetSaveSize();
    KeepActor keep(t);
    std::vector<U32> a(size / 4 + kRoom);
    S32 enabled = t->enabled, camera = t->hasCamera;
    t->enabled = 1;
    t->hasCamera = 0;
    t->checkpointOnce = 0;
    t->SaveRestore(a.data(), 1);
    Check((At<U32>(a, 0x18) & 0xA4000000) == 0x80000000, "bits of a trigger box", name);
    t->enabled = 0;
    t->SaveRestore(a.data(), 0);
    Check(t->enabled == 1 && !t->hasCamera, "a trigger box comes back", name);
    t->enabled = enabled;
    t->hasCamera = camera;
}

// The arena gives each catapult a driver from a list of its script, whose items are cells.
void Drivers(CEnemy* driver)
{
    Vec3f pos = driver->CActor::pos;
    CCatapult* catapult = new (MemAlloc(sizeof(CCatapult), 16)) CCatapult(0, 0, 0, gShadows, gWorld->shadowModel, &gWorld->weapons, &pos, 0.0f, -1);
    // By hand: the methods of Array would take their memory from the C++ library in this file.
    ArrayS32& list = *(ArrayS32*)MemAlloc(sizeof(ArrayS32), 8);
    memset(&list, 0, sizeof(list));
    list.data = (S32*)MemAlloc(4 * sizeof(S32), 8);
    list.count = 3;
    list.cap = 4;
    list.data[0] = 0;
    list.data[1] = (int)(ScriptBits)(CActor*)driver;
    list.data[2] = -1;
    catapult->HandleEvent(EVENT_TO_ACTORS | 0x136, &list, 0);
    Check(catapult->rider == driver && list.data[1] == 0 && list.data[2] == -1, "the driver of a catapult", driver->ts->Name());
    catapult->rider = 0;
    catapult->HandleEvent(EVENT_TO_ACTORS | 0x136, &list, 0);
    Check(!catapult->rider, "a list without a driver", driver->ts->Name());
    delete catapult;
    MemFree(list.data);
    MemFree(&list);
}

// Three plants for each of three settings, taken away in every order. The plants are only addresses here.
void Plants()
{
    static char place[9];
    const char* model[3] = { "envTestA", "envTestB", "envTestC" };
    int order[9][9] = { { 0, 1, 2, 3, 4, 5, 6, 7, 8 }, { 8, 7, 6, 5, 4, 3, 2, 1, 0 }, { 4, 3, 5, 1, 0, 2, 7, 6, 8 }, { 1, 4, 7, 0, 3, 6, 2, 5, 8 } };
    PlantParams* before = gPlantParams;
    for (int k = 0; k < 4; k++) {
        for (int i = 0; i < 9; i++) Plant__AcquireReference((CPlant*)(place + i), model[i / 3], 0);
        for (int i = 0; i < 9; i++) {
            Plant__ReleaseReference((CPlant*)(place + order[k][i]));
            int left = 0, sum = 0;
            for (PlantParams* p = gPlantParams; p != before; p = p->next) {
                sum += p->userCount;
                for (PlantUser* u = p->users; u; u = u->next) left++;
            }
            Check(left == 8 - i && sum == 8 - i, "plants that are left", "Plants");
        }
        Check(gPlantParams == before, "the list of settings is as before", "Plants");
    }
}

// What a mover stands on is deleted after the mover has begun the picture. That is when the actors of the checkpoint come back after a death: the avatar
// dies in its PreUpdate, and the actors that are not saved go at once (CAvatar__Die).
template <class F> bool Supports(F run)
{
    CMover *mover = 0, *under = 0;
    for (CActor* a : Actors()) {
        if (!IsType(a, kClass_Mover) || !a->active || a->dying || a->holdCount > 0) continue;
        CMover* m = (CMover*)a;
        if (!m->envActive || !m->groupNode || !CProtagonist__IsUnattached(m)) continue;
        if (!mover) mover = m;
        else { under = m; break; }
    }
    if (!under) return false;
    CProtagonist__AttachTo(mover, under);
    run(1);
    if (CProtagonist__GetParent(mover) != under) return false;
    mover->PreUpdate();
    if (!mover->envActive) return false;
    Check(mover->support == under, "a mover knows what it stands on", mover->ts->Name());
    under->dying = 1;
    ActorList__DeleteDying(&gActorMgr->all);
    mover->BeginStep();
    Check(!mover->support, "a mover forgets what it stood on when that is deleted", mover->ts->Name());
    return true;
}

// The avatar loses the sheep that it holds only while it walks with it. The block's script asks for that in every mode.
void SwingingBlock(CActor* block, CAvatar* avatar, CMover* sheep)
{
    ts_Actor* ts = block->ts;
    AvatarModeRoam* roam = (AvatarModeRoam*)(AvatarMode*)avatar->modes[AVATAR_MODE_ROAM];
    avatar->held = sheep;
    for (int mode = 0; mode < (int)(sizeof(avatar->modes) / sizeof(avatar->modes[0])); mode++) {
        for (int sheepState = 0; sheepState < 2; sheepState++) {
            if (!avatar->modes[mode]) continue;
            avatar->mode = mode;
            roam->state = sheepState ? (AvatarRoamState*)&roam->sheep : &roam->standard;
            sheep->vel.Set(0.0f, 0.0f, 0.0f);
            for (int i = 0; i < 3; i++) ts_PushFloat(ts, TS_THREAD_AI, 1.0f);
            ts_PushInt(ts, TS_THREAD_AI, (int)(ScriptBits)(CActor*)avatar);
            SwingingBlock__RammedActor(ts, TS_THREAD_AI);
            Check((sheep->vel.y != 0.0f) == (mode == AVATAR_MODE_ROAM && sheepState), "a swinging block and a sheep that is held", ("mode " + std::to_string(mode)).c_str());
        }
    }
}
}

int main(int argc, char** argv)
{
    if (argc < 2) { fprintf(stderr, "usage: creatures_test IMAGE [LEVEL]\n"); return 2; }
    setvbuf(stdout, 0, _IONBF, 0);
    Disc__Open(argv[1]);
    gSkipTitle = 1;
    EngineBase__InitializeSystem(gEngine, 1, argv);
    gEngine->Init("");
    gLevelRequest.level = CGameMgr__FindLevel(gGame, argc > 2 ? argv[2] : "ARENA");
    gGame->setup.state = SETUP_LEVEL;
    gGame->SetMode(CGameMgr::kLevel);
    CWorld* world = (CWorld*)gGame->nextState;
    world->Init();
    auto run = [&](int pictures) { for (int i = 0; i < pictures; i++) { gTime.Tick(); world->Update(); } };
    run(60);
    std::map<std::string, int> seen;
    CEnemy* driver = 0;
    for (CActor* a : Actors()) {
        if (IsType(a, kClass_Enemy)) {
            CEnemy* e = (CEnemy*)a;
            seen["enemies"]++;
            Enemy(e, world->players[0]);
            if (!driver && e->kind == ENEMY_GRUNT) driver = e;
        } else if (IsType(a, kClass_TriggerBox)) {
            seen["trigger boxes"]++;
            Trigger((CTriggerBox*)a);
        }
    }
    if (driver && world->setup->level == LEVEL_ARENA) { seen["drivers"]++; Drivers(driver); }      // only there the catapult has its files
    Plants();
    run(120);
    for (CActor* a : Actors())
        if (IsType(a, kClass_Enemy) || IsType(a, kClass_Plant)) CActor__MarkForDeath(a, 0.0f);
    run(30);
    if (Supports(run)) seen["movers on another"]++;
    CActor* block = 0;
    CMover* sheep = 0;
    for (CActor* a : Actors()) {
        if (IsType(a, kClass_Simple) && a->ts->threads[TS_THREAD_AI] && ((CSimple*)a)->actorType == ACTOR_SWINGING_BLOCK) block = a;
        if (IsType(a, kClass_Mover) && ((CSimple*)a)->actorType == ACTOR_SHEEP) sheep = (CMover*)a;
    }
    if (block && sheep) { seen["swinging blocks"]++; SwingingBlock(block, world->players[0], sheep); }
    int left = 0;
    for (CActor* a : Actors()) if (IsType(a, kClass_Plant)) left++;
    Check(left == 0 && !gPlantParams, "all plants are gone with their settings", "world");
    for (auto& s : seen) printf("%d %s, ", s.second, s.first.c_str());
    printf("%d checks, %d failed\n", gChecks, gFailed);
    _exit(gFailed ? 1 : 0);
}
