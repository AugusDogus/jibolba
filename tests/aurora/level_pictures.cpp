// level_pictures IMAGE LEVEL PICTURES FILE.ppm [FOLDER]: runs a level like level_run --input, with Aurora behind the game's GX calls and without a window, and writes the last picture.
// A frame for the work on the drawing code, no check yet: Aurora stops the program where the game still draws in a way that it does not understand (arrays without a size, writes to the
// FIFO that do not go through functions).
#include "game/functions.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/world.h"
#include "probe/unit_order.h"
#include "sdk/dvd.h"
#include "sdk/gx_main.h"
#include "sdk/null_functions.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

extern "C" S32 gSkipTitle;

int main(int argc, char** argv)
{
    UnitOrder__Check();
    if (argc < 5) { printf("level_pictures IMAGE LEVEL PICTURES FILE.ppm [FOLDER]\n"); return 2; }
    setvbuf(stdout, 0, _IONBF, 0);
    gx_main::Settings settings;
    settings.headless = settings.wait_for_pipelines = true;
    settings.folder = argc > 5 ? argv[5] : nullptr;
    if (!gx_main::Start(settings)) return 1;
    Disc__Open(argv[1]);
    gSkipTitle = 1;
    if (!gx_main::BeginPicture()) return 1;     // the start of the engine sends commands, too, and waits until they are done
    EngineBase__InitializeSystem(gEngine, 1, argv);
    printf("engine started: %d\n", gEngine->Init(""));
    gLevelRequest.level = CGameMgr__FindLevel(gGame, argv[2]);
    gGame->setup.state = SETUP_LEVEL;
    gGame->SetMode(CGameMgr::kLevel);
    CWorld* world = (CWorld*)gGame->nextState;
    printf("world started: %d\n", world->Init());
    gx_main::EndPicture();
    gGame->nextState = 0;
    gGame->state = world;
    for (int k = 0; k < 4; k++) gEngine->pads[k].error = k ? -1 : 0;
    gx_main::Picture picture;
    for (int i = 0, n = atoi(argv[3]); i < n; i++) {
        if (!gx_main::BeginPicture()) { printf("picture %d was not begun\n", i); return 1; }
        gEngine->RunFrame();
        if (i < n - 1) gx_main::EndPicture();
        else if (!gx_main::EndPictureAndRead(&picture)) { printf("picture %d could not be read\n", i); return 1; }
        if (i % 30 == 0 || i == n - 1) { gx_main::Counters c = gx_main::LastPicture(); printf("picture %d: %u draws, %u joined, %u bytes of vertices\n", i, c.draws, c.merged_draws, c.vertex_bytes); }
    }
    if (FILE* out = fopen(argv[4], "wb")) {
        fprintf(out, "P6\n%u %u\n255\n", picture.width, picture.height);
        for (size_t i = 0; i < picture.rgba.size(); i += 4) fwrite(&picture.rgba[i], 1, 3, out);
        fclose(out);
    }
    NullFunctions__Report();
    printf("finished\n");
    _exit(0);
}
