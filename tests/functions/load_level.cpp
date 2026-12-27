// Loads a level as the game does it, without a picture.
#include "game/functions.h"
#include "game/engine.h"
#include "game/files.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/world.h"
#include "sdk/dvd.h"
#include <stdio.h>

extern "C" S32 gSkipTitle;

bool LoadLevel(const char* image, const char* level)
{
    Disc__Open(image);
    gSkipTitle = 1;
    char name[] = "tak2", *arguments[] = { name, 0 };
    EngineBase__InitializeSystem(gEngine, 1, arguments);
    if (!gEngine->Init("")) { fprintf(stderr, "The engine did not start with the disc image %s.\n", image); return false; }
    gLevelRequest.level = CGameMgr__FindLevel(gGame, level);
    if (gLevelRequest.level < 0) { fprintf(stderr, "The disc has no level %s.\n", level); return false; }
    gGame->setup.state = SETUP_LEVEL;
    gGame->SetMode(CGameMgr::kLevel);
    if (!((CWorld*)gGame->nextState)->Init()) { fprintf(stderr, "The level %s was not loaded.\n", level); return false; }
    return true;
}
