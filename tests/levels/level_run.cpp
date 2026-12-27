// Runs one level of the game without a window: the game's own start-up, its loader, then pictures without or with random input.
//   level_run IMAGE LEVEL PICTURES [options]        prints Tak's place every 30 pictures
//   level_run IMAGE --disc                          converts every chunk of the disc and compares it with the console's bytes
// Options:
//   --input SEED            random buttons and sticks for the whole engine; without it only the world is updated
//   --heap-fill BYTE        value of new memory
//   --functions FILE        collision and animation of fixed inputs, for a comparison with the translated functions
//   --scripts NAMES FILE    log of the native functions that scripts call; NAMES is docs/port/natives.tsv
//   --seeds DUMP RETRACE    random numbers and clock from a memory dump of the reference
//   --compare DUMP          the loaded chunks against a memory dump of the reference
//   --dump PICTURE FILE     writes the arena at a picture and stops
//   --saves PICTURE         saves and restores all actors at a picture
#include "game/functions.h"
#include "game/avatar.h"
#include "game/engine.h"
#include "game/files.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/world.h"
#include "port/arena.h"
#include "data/cell.h"
#include "data/heap.h"
#include "probe/unit_order.h"
#include "sdk/dvd.h"
#include "sdk/null_functions.h"
#include "tests/actors/save_records.h"
#include "tests/data/disc_chunks.h"
#include "tests/levels/probes.h"
#include <chrono>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>

extern "C" S32 gSkipTitle;

namespace {
struct Options {
    const char* image = 0;
    const char* level = "ST1D1";
    int pictures = 0;
    bool disc = false;
    U32 input = 0;
    const char* functions = 0;
    const char* scriptNames = 0;
    const char* scriptLog = 0;
    const char* seeds = 0;
    int seedRetrace = 0;
    const char* compare = 0;
    int dumpPicture = -1;
    const char* dumpFile = 0;
    int savePicture = -1;
};

[[noreturn]] void Usage(const char* why)
{
    fprintf(stderr, "level_run: %s\nusage: level_run IMAGE LEVEL PICTURES [--input SEED] [--heap-fill BYTE] [--functions FILE] [--scripts NAMES FILE]\n"
        "       [--seeds DUMP RETRACE] [--compare DUMP] [--dump PICTURE FILE] [--saves PICTURE]\n       level_run IMAGE --disc\n", why);
    exit(2);
}

Options Parse(int argc, char** argv)
{
    Options o;
    int place = 0;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&] { if (++i == argc) Usage(("a value is missing behind " + a).c_str()); return argv[i]; };
        if (a == "--disc") o.disc = true;
        else if (a == "--input") o.input = strtoul(next(), 0, 0);
        else if (a == "--heap-fill") gHeapFill = atoi(next());
        else if (a == "--functions") o.functions = next();
        else if (a == "--scripts") { o.scriptNames = next(); o.scriptLog = next(); }
        else if (a == "--seeds") { o.seeds = next(); o.seedRetrace = atoi(next()); }
        else if (a == "--compare") o.compare = next();
        else if (a == "--dump") { o.dumpPicture = atoi(next()); o.dumpFile = next(); }
        else if (a == "--saves") o.savePicture = atoi(next());
        else if (a[0] == '-') Usage(("unknown option " + a).c_str());
        else if (place == 0) { o.image = argv[i]; place++; }
        else if (place == 1) { o.level = argv[i]; place++; }
        else if (place == 2) { o.pictures = atoi(argv[i]); place++; }
        else Usage(("one argument too many: " + a).c_str());
    }
    if (!o.image) Usage("no disc image was given");
    return o;
}

double Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

void Dump(const char* path)
{
    FILE* f = fopen(path, "wb");
    if (!f || fwrite(gArena, 1, 40 << 20, f) != 40 << 20 || fclose(f)) { fprintf(stderr, "The dump %s cannot be written.\n", path); _exit(1); }
    _exit(0);
}
}

int main(int argc, char** argv)
{
    UnitOrder__Check();
    Options o = Parse(argc, argv);
    setvbuf(stdout, 0, _IONBF, 0);
    Disc__Open(o.image);
    gSkipTitle = 1;
    if (o.disc) _exit(DiscChunks__Test() ? 0 : 1);
    DiscChunks__Watch();
    EngineBase__InitializeSystem(gEngine, 1, argv);
    double t0 = Now();
    int ok = gEngine->Init("");
    double t1 = Now();
    printf("engine started: %d; %d reads, %.1f MB\n", ok, gDiscReads, gDiscBytes / 1e6);
    gLevelRequest.level = CGameMgr__FindLevel(gGame, o.level);
    gGame->setup.state = SETUP_LEVEL;
    printf("level %s: %d\n", o.level, gLevelRequest.level);
    if (o.scriptLog) Probes__LogScripts(o.scriptNames, o.scriptLog);
    if (o.seeds) DiscChunks__Seeds(o.seeds, o.seedRetrace);
    gGame->SetMode(CGameMgr::kLevel);
    CWorld* world = (CWorld*)gGame->nextState;
    double t2 = Now();
    ok = world->Init();
    double t3 = Now();
    printf("world started: %d; %d reads, %.1f MB\n", ok, gDiscReads, gDiscBytes / 1e6);
    if (o.functions) Probes__Functions(o.functions);
    U32 seed = o.input;
    if (seed) {
        gGame->nextState = 0;
        gGame->state = world;
        for (int k = 0; k < 4; k++) gEngine->pads[k].error = k ? -1 : 0;
    }
    for (int i = 0; i < o.pictures; i++) {
        if (i == o.dumpPicture) Dump(o.dumpFile);
        if (i == o.savePicture && SaveRecords__Test()) _exit(1);
        if (seed) {
            PadState& pad = gEngine->pads[0];
            if (i % 15 == 0) {
                auto next = [&] { seed = seed * 1103515245u + 12345u; return seed >> 16 & 0x7FFF; };
                pad.stickX = (int)(next() % 255) - 127;
                pad.stickY = (int)(next() % 255) - 127;
                pad.button = next() % 3 ? 0 : 1 << (8 + next() % 4);
            }
            gEngine->RunFrame();
        } else {
            gTime.Tick();
            world->Update();
        }
        if (i % 30 == 0 && gWorld && gWorld->players[0]) { Vec3f p = gWorld->players[0]->CActor::pos; printf("frame %d: Tak at %.3f %.3f %.3f\n", i, p.x, p.y, p.z); }
    }
    printf("start %.0f ms, level %.0f ms, %d frames %.0f ms\n", t1 - t0, t3 - t2, o.pictures, Now() - t3);
    printf("%.1f MB in use, %d addresses outside of the heap in cells\n", gLiveBytes / 1e6, gOutsideCount);
    if (o.compare) DiscChunks__Compare(o.compare);
    NullFunctions__Report();
    printf("finished\n");
    _exit(0);       // the game never destroys its global objects
}
