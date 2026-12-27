// Saves and loads as the menus of the game do, in any level, with a memory card in the slot.
//   save_run IMAGE LEVEL CARD LONGEST [options]     ends 600 retraces after the last step, and with an error if the steps take more than LONGEST retraces
//   --input KIND SEED       as in level_run
//   --save SLOT RETRACE     saves into slot 1 to 3 at this retrace, or at the first one behind it at which the game lets the player save (as often as you like)
//   --load SLOT RETRACE     loads the slot; its level then starts
//   --again SLOT            when the loaded level is there, and before anything moves in it, saves it into this slot: the two files should have the same records
//   --actors                prints all actors at the end
//   --real                  the clock of the host: the saves then have its date
//   --date                  only the date of the host, as in the player's program
#include "game/functions.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/tasks.h"
#include "game/world.h"
#include "probe/unit_order.h"
#include "sdk/card.h"
#include "sdk/dvd.h"
#include "sdk/os_thread.h"
#include "sdk/os_time.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include "tests/levels/input.h"
#include "tests/levels/state.h"
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>
#include <vector>

extern "C" S32 gSkipTitle;
extern "C" int Game__Main(int argc, char** argv);

namespace {
struct Step { bool load; int slot, retrace; };
std::vector<Step> sSteps;
int sLast, sAgain = -1, sAnswer;
Step sNow;
bool sBusy, sLoading, sActors;
S32 sLevelBefore;

[[noreturn]] void Fail(const std::string& why) { fprintf(stderr, "save_run: %s\n", why.c_str()); _exit(2); }

// On the stack of a task, as in the menus.
void Run()
{
    SaveGame* save = gGame->saveGame;
    SaveGame__SelectSlot(save, sNow.slot);
    save->slot = sNow.slot;
    if (!sNow.load) sAnswer = SaveGame__WriteToCard(save);
    else if (!(sAnswer = SaveGame__LoadFromCard(save))) {
        gLevelRequest.restore = 1;
        CWorld__FinishForLoadedGame(gWorld);
        sLoading = true;
    }
    printf("%s %d at %lld: %d, level %s\n", sNow.load ? "load" : "save", sNow.slot + 1, gRetraces, sAnswer, (const char*)gLevels[gLevelRequest.level].name);
    if (sAnswer) Fail("the game could not do it; the number is a CardResult");
    sBusy = false;
    Task__Exit();
}
void Start(Step step)
{
    sNow = step;
    sBusy = true;
    Task__Create(Run, 0, 0, 0, 0x10000, 0x10000, 3);
}

void OnRetrace()
{
    static bool started;
    if (gWorld) started = true;
    if (gGame && !started) gGame->setup.state = SETUP_LEVEL;
    if (gGame) gGame->idleTime = 0;
    if (sLoading && !gLevelRequest.restore) {
        sLoading = false;
        printf("applied at %lld\n", gRetraces);
        if (sAgain >= 0) Start(Step{ false, sAgain, 0 });
    }
    bool there = gWorld && gWorld->GetPlayer(0) && gGame->saveGame && !sBusy && !sLoading;
    if (there && !sSteps.empty() && gRetraces >= sSteps[0].retrace && (sSteps[0].load || SaveGame__CanSaveNow(gGame->saveGame))) {
        Start(sSteps[0]);
        sSteps.erase(sSteps.begin());
    }
    static long long since;
    if (sBusy || sLoading || !sSteps.empty()) {
        since = gRetraces;
        if (gRetraces > sLast) Fail("this took too long");
    }
    // The pause menu has no entry for saving in these.
    bool never = gWorld && gGame->setup.state == SETUP_LEVEL && ((gLevels[gGame->setup.level].flags & LEVEL_DINKY_GAME) || gGame->setup.level == LEVEL_FINAL || gGame->setup.level == LEVEL_INTRO);
    if (never) printf("the game does not save in this level\n");
    else if (gRetraces < since + 600) return;
    if (sActors) State__PrintActors((int)gRetraces);
    State__Print((int)gRetraces);
    Card__Remove();
    printf("finished\n");
    fflush(stdout);
    _exit(0);
}
int Slot(const char* text)
{
    int slot = atoi(text) - 1;
    if (slot < 0 || slot > 2) Fail("a slot is 1, 2 or 3");
    return slot;
}
}

int main(int argc, char** argv)
{
    UnitOrder__Check();
    if (argc < 5) Fail("usage: save_run IMAGE LEVEL CARD LONGEST [--input KIND SEED] [--save SLOT RETRACE]... [--load SLOT RETRACE] [--again SLOT] [--actors] [--real] [--date]");
    setvbuf(stdout, 0, _IOLBF, 0);
    sLast = atoi(argv[4]);
    for (int i = 5; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&] { if (++i == argc) Fail("a value is missing behind " + a); return argv[i]; };
        if (a == "--input") { InputKind kind = Input__Kind(next()); Input__Begin(kind, atoi(next())); gPadSource = Input__Read; }
        else if (a == "--save" || a == "--load") { int slot = Slot(next()); sSteps.push_back(Step{ a == "--load", slot, atoi(next()) }); }
        else if (a == "--again") sAgain = Slot(next());
        else if (a == "--actors") sActors = true;
        else if (a == "--real") Time__UseHostClock();
        else if (a == "--date") Time__UseHostDate();
        else Fail("unknown option " + a);
    }
    Disc__Open(argv[1]);
    std::string error = Card__Insert(argv[3]);
    if (!error.empty()) Fail(error);
    gSkipTitle = 1;
    gLevelRequest.level = CGameMgr__FindLevel(0, argv[2]);
    if (gLevelRequest.level < 0) Fail(std::string("the game has no level ") + argv[2]);
    Retrace__On(kRetraceTest, OnRetrace);
    static char* game[] = { argv[0], 0 };
    Threads__Run([] { Game__Main(1, game); });
    Fail("the game has left its main");
}
