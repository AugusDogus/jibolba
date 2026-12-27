#include "state.h"
#include "game/functions.h"
#include "game/actor.h"
#include "game/actor_mgr.h"
#include "game/avatar.h"
#include "game/chain.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/random.h"
#include "game/world.h"
#include "clib/rand.h"
#include <math.h>
#include <set>
#include <stdio.h>
#include <string.h>

namespace {
std::set<int> sLevels;
double sWay;                    // units that Tak went, without jumps of more than 20 in one step (doors, falls out of the level)
int sLost;                      // lines with an actor whose place is not a number
Vec3f sLast;
bool sHasLast;

struct Hash {
    U32 value = 2166136261u;
    void Add(U32 word) { for (int i = 0; i < 4; i++) value = (value ^ (word >> i * 8 & 0xFF)) * 16777619u; }
    // The bits of a float; what is not a number has different bits from one compiler to the next.
    void Add(const float* f, int count) { for (int i = 0; i < count; i++) { U32 word; memcpy(&word, f + i, 4); Add(isnan(f[i]) ? 0x7FC00000u : word); } }
};
bool IsPlace(const Vec3f& p) { return isfinite(p.x) && isfinite(p.y) && isfinite(p.z); }
bool HasPlace(const CActor* a) { return IsPlace(a->pos); }

// The first chain of bones (hair, feathers, ropes) of an actor with a node that is no number, or 0. It would stay so until an animation puts it back.
const DynamicBoneChain* LostChain(const CActor* a)
{
    if (!a->chains) return 0;
    for (const ModelBoneChain* top = a->chains->first; top; top = top->next)
        for (const DynamicBoneChain* c = top; c; c = c->nextChain)
            for (int i = 0; i < c->count; i++) if (!IsPlace(c->links[i].pos)) return c;
    return 0;
}
}

void State__Print(int picture)
{
    CAvatar* tak = gWorld ? gWorld->players[0] : 0;
    if (tak) {
        Vec3f p = tak->CActor::pos;
        printf("frame %d: Tak at %.3f %.3f %.3f\n", picture, p.x, p.y, p.z);
        double d = sHasLast ? hypot(p.x - sLast.x, p.z - sLast.z) : 0;
        if (d < 20) sWay += d;
        sLast = p;
    }
    sHasLast = tak != 0;
    int level = gGame ? (int)gGame->setup.level : -1, count = 0;
    sLevels.insert(level);
    Hash hash;
    const char* lost = 0;
    if (gActorMgr) for (ActorListNode* n = gActorMgr->all.head; n; n = n->next) {
        CActor* a = n->actor;
        count++;
        hash.Add(a->serial);
        hash.Add(&a->pos.x, 3);
        hash.Add((const float*)&a->rot, 9);
        hash.Add(&a->vel.x, 3);
        if (!HasPlace(a) && !lost) lost = a->GetTypeName();
        else if (const DynamicBoneChain* c = LostChain(a)) printf("hair %d: the chain of bones %s of a %s is no number any more\n", picture, (const char*)c->name, a->GetTypeName());
    }
    printf("state %d: level %d, %d actors %08X, random %08X %08X, time %u\n", picture, level, count, hash.value, (U32)gRandom.seed, gRandNext, gTime.ms);
    if (lost) { sLost++; printf("lost %d: a %s has no place any more\n", picture, lost); }
}

void State__PrintActors(int picture)
{
    printf("picture %d: random %08X %08X, time %u\n", picture, (U32)gRandom.seed, gRandNext, gTime.ms);
    if (gActorMgr) for (ActorListNode* n = gActorMgr->all.head; n; n = n->next) {
        CActor* a = n->actor;
        printf("  %d %s \"%s\" at %.9g %.9g %.9g speed %.9g %.9g %.9g axis %.9g %.9g %.9g\n", a->serial, a->GetTypeName(), a->ts ? a->ts->actorInfo.name : "",
            a->pos.x, a->pos.y, a->pos.z, a->vel.x, a->vel.y, a->vel.z, ((const float*)&a->rot)[0], ((const float*)&a->rot)[1], ((const float*)&a->rot)[2]);
    }
}

void State__Summary() { printf("Tak went %.0f units, levels seen: %zu, lines with a lost actor: %d\n", sWay, sLevels.size(), sLost); }
