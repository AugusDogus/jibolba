// The game's tasks in a real level: task_run IMAGE. Starts those that take a special moment of play (the throw of a sheep, the watch over the bolas) or that no
// level of the disc uses (loading a database in the background), and lets the game go on until each has ended. Exit code 0 if they did their work. The
// fourth, the menu of the memory card, runs with the tape `menu` of the reference and in tests with random input.
#include "game/functions.h"
#include "game/actor_mgr.h"
#include "game/avatar.h"
#include "game/avatar_modes.h"
#include "game/engine.h"
#include "game/files.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/tasks.h"
#include "game/world.h"
#include "probe/unit_order.h"
#include "sdk/dvd.h"
#include "sdk/os_thread.h"
#include <stdio.h>
#include <unistd.h>

extern "C" S32 gSkipTitle;

namespace {
int sFailed;
void Check(const char* what, bool good) { printf("%s: %s\n", good ? "good" : "FAILED", what); sFailed += !good; }

int CountTasks() { int n = 0; for (Task* t = gActiveTasks.head; t; t = t->next) n++; return n; }

// Pictures until no task is left, or `most`.
int RunUntilDone(int most)
{
    int n = 0;
    while (n < most && CountTasks()) { gEngine->RunFrame(); n++; }
    return n;
}

DatabaseFile* sLoaded;
void Background()
{
    std::vector<char> bytes = Disc__Read("data_gcn/players/dave/dave.dbl");
    char* data = (char*)MemAlloc((int)bytes.size(), 32);
    memcpy(data, bytes.data(), bytes.size());
    Database__LoadFromMemoryAsync("players\\dave\\dave.dbl", data, (int)bytes.size(), 0, &sLoaded, [](void* owner, DatabaseFile* file) { *(DatabaseFile**)owner = file; });
    Check("the background task waits for its turn", CountTasks() == 1 && !sLoaded);
    int pictures = RunUntilDone(1000);
    Check("a database is loaded chunk by chunk, one in a picture", sLoaded && pictures > 3 && pictures < 1000 && !CountTasks());
    printf("      %d pictures\n", pictures);
}

void Sheep(CAvatar* tak, AvatarModeRoam* roam)
{
    // Any actor of the sheep's class will do.
    ActorListNode* node = gActorMgr->all.Next(0);
    while (node && !IsType(node->actor, kClass_Mover)) node = gActorMgr->all.Next(node);
    if (!node) return Check("an actor to throw", false);
    CMover* sheep = (CMover*)node->actor;
    CActor* held = tak->held;
    tak->held = sheep;
    sheep->onGround = 0;
    MoveSheepFromTarget(&roam->sheep);
    tak->held = held;
    float before = sheep->vel.y;
    Task__UpdateAll(0, 0, 0);
    Check("the throw gives the sheep its speed", CountTasks() == 1 && before != 6.5f && sheep->vel.y == 6.5f);
    Task__UpdateAll(0, 0, 0);
    Check("the throw waits for the ground", CountTasks() == 1);
    sheep->onGround = 1;
    Task__UpdateAll(0, 0, 0);
    Check("the throw ends there", !CountTasks() && sheep->vel.x == 0.0f && sheep->vel.z == 0.0f && sheep->gravity == -9.8f);
}

void Bolas(CAvatar* tak, AvatarModeRoam* roam)
{
    CAvatar__StartAnimation(tak, AVATAR_UPPER_BOLA_SWING, 0, 1, TS_THREAD_ANIM2, 1);
    CActor__SetAnimScriptVarInt(tak, "bolaState", 1, TS_THREAD_ANIM2);
    AvatarRoamStandard__StartBolaTask(&roam->standard);
    Check("the watch over the bolas is on", CountTasks() == 1 && roam->standard.bolaTaskRunning);
    float health = tak->health;
    int mode = tak->mode;
    tak->health = 0.0f;
    tak->mode = AVATAR_MODE_ROAM;           // the level begins with a cutscene
    tak->heldWeapon = AVATAR_HOLDS_BOLAS;
    Task__UpdateAll(0, 0, 0);
    bool on = CountTasks() == 1;
    tak->heldWeapon = 0;
    for (int i = 0; i < 2; i++) Task__UpdateAll(0, 0, 0);
    Check("the watch ends when the bolas are put away", on && !CountTasks() && !roam->standard.bolaTaskRunning);
    tak->health = health;
    tak->mode = mode;
}

void Game()
{
    static char name[] = "tak2";
    char* arguments[] = { name, 0 };
    EngineBase__InitializeSystem(gEngine, 1, arguments);
    gEngine->Init("");
    gLevelRequest.level = CGameMgr__FindLevel(gGame, "ST1D1");
    gGame->setup.state = SETUP_LEVEL;
    gGame->SetMode(CGameMgr::kLevel);
    gGame->state = 0;               // SetMode has deleted the title; the first picture starts the level
    for (int i = 0; i < 120; i++) gEngine->RunFrame();
    CAvatar* tak = gWorld->players[0];
    AvatarModeRoam* roam = (AvatarModeRoam*)tak->modes[AVATAR_MODE_ROAM];
    Check("no task yet", !CountTasks());
    Background();
    Sheep(tak, roam);
    Bolas(tak, roam);
    for (int i = 0; i < 60; i++) gEngine->RunFrame();
}
}

int main(int argc, char** argv)
{
    UnitOrder__Check();
    if (argc != 2) { fprintf(stderr, "usage: task_run IMAGE\n"); _exit(2); }
    setvbuf(stdout, 0, _IOLBF, 0);
    Disc__Open(argv[1]);
    gSkipTitle = 1;
    Threads__Run(Game);
    printf(sFailed ? "%d failed\n" : "all good\n", sFailed);
    fflush(stdout);
    _exit(sFailed != 0);
}
