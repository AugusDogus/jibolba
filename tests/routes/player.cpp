#include "player.h"
#include "game/functions.h"
#include "game/actor_mgr.h"
#include "game/avatar.h"
#include "game/cutscene.h"
#include "game/enemy_class.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/menu.h"
#include "game/script.h"
#include "game/fighter.h"
#include "game/simple.h"
#include "game/world.h"
#include "sdk/bink.h"
#include <math.h>
#include <string.h>

PlayerView Player__Look()
{
    PlayerView v;
    memset(&v, 0, sizeof v);
    v.level = gGame ? (int)gGame->setup.level : -1;
    if (!gWorld || (AppState*)gWorld != gGame->state || !gWorld->players[0]) return v;
    CAvatar* tak = gWorld->players[0];
    v.there = true;
    v.pos = tak->CActor::pos;
    v.vel = tak->CActor::vel;
    v.yaw = tak->yaw;
    v.health = tak->health;
    v.mode = tak->mode;
    if (tak->mode == AVATAR_MODE_ROAM) v.state = AvatarModeRoam__GetStateId(&tak->roamMode);
    v.guise = tak->inventory->guise;
    v.hand = tak->inventory->handItem;
    v.juju = tak->inventory->slots[AVATAR_ITEM_JUJU].amount;
    v.ground = tak->mode == AVATAR_MODE_ROAM && tak->roamMode.onGround;
    v.control = tak->input && tak->input->enabled && gWorld->playerControl && !gWorld->leaving && !gWorld->paused && !gWorld->hud->messageOpen && !Player__InScene();
    return v;
}

bool Player__InScene() { return (((CutscenePlayer*)gGame->cutscenePlayer)->flags & CUTSCENE_RUNNING) != 0; }
const char* Player__LevelName(int level) { return level >= 0 ? gLevels[level].name : "none"; }

std::string Player__Text(const PlayerView& p)
{
    char b[300];
    MovieProgress movie = Movies__Progress();
    if (!p.there && movie.frame < movie.frames) snprintf(b, sizeof b, "%s, movie %s %d of %d", Player__LevelName(p.level), movie.path.c_str(), movie.frame, movie.frames);
    else if (!p.there) snprintf(b, sizeof b, "%s, nobody there", Player__LevelName(p.level));
    else snprintf(b, sizeof b, "%s %.2f %.2f %.2f yaw %.2f mode %d.%d%s health %.2f juju %.0f guise %d hand %d%s", Player__LevelName(p.level), p.pos.x, p.pos.y, p.pos.z, p.yaw,
        p.mode, p.state, p.ground ? " ground" : "", p.health, p.juju, p.guise, p.hand, p.control ? "" : " (no control)");
    return b;
}

void Player__Stick(float x, float z, float length, signed char* stickX, signed char* stickY)
{
    const float* row = (const float*)&gWorld->cameraMgrs[0].rot;
    float rx = row[0], rz = row[2], bx = row[6], bz = row[8];           // to the right, and backwards
    float r = sqrtf(rx * rx + rz * rz), b = sqrtf(bx * bx + bz * bz), way = sqrtf(x * x + z * z);
    *stickX = *stickY = 0;
    if (r < 0.01f || b < 0.01f || way < 0.0001f) return;
    float right = (x * rx + z * rz) / (r * way), ahead = -(x * bx + z * bz) / (b * way);
    *stickX = (signed char)lrintf(right * 100.0f * length);
    *stickY = (signed char)lrintf(ahead * 100.0f * length);
}

bool Player__HasName(CActor* a, const char* name)
{
    if (*name == '*') return IsType(a, kClass_Simple) && !strcasecmp(((CSimple*)a)->name, name + 1);
    return a->ts && !strcasecmp(a->ts->Name(), name);
}
CActor* Player__FindActor(const char* name)
{
    if (!gWorld || !gActorMgr) return 0;
    for (ActorListNode* n = gActorMgr->all.head; n; n = n->next) if (Player__HasName(n->actor, name)) return n->actor;
    return 0;
}
FoeView Player__Foes(const char* name)
{
    FoeView f = { 0.0f, 40.0f, 0, 0 };
    if (!gWorld || !gActorMgr || !gWorld->players[0]) return f;
    const Vec3f at = gWorld->players[0]->CActor::pos;
    const bool all = !strcmp(name, "all");
    for (ActorListNode* n = gActorMgr->protagonists.head; n; n = n->next) {
        CActor* a = n->actor;
        if (all ? !IsType(a, kClass_Enemy) : !Player__HasName(a, name)) continue;
        if (IsType(a, kClass_Fighter) && ((CFighter*)a)->IsDead()) continue;
        if (IsType(a, kClass_Enemy) && ((CEnemy*)a)->health > 1e6f) continue;   // one who only looks on
        float away = hypotf(a->pos.x - at.x, a->pos.z - at.z);
        if (away > 40.0f || fabsf(a->pos.y - at.y) > 12.0f || (all && away > 25.0f)) continue;
        f.health += IsType(a, kClass_Enemy) ? fmaxf(((CEnemy*)a)->health, 0.02f) : 1.0f;
        if (away < f.away) { f.away = away; f.nearest = a; f.state = IsType(a, kClass_Enemy) ? (int)((CEnemy*)a)->state : a->ts && a->ts->threads[TS_THREAD_ANIM] ? a->ts->threads[TS_THREAD_ANIM]->label >> 8 : 0; }
    }
    return f;
}
