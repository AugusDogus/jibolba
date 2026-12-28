// Runs one level of the game without a window: the game's own start-up, its loader, then pictures without or with input.
//   level_run IMAGE LEVEL PICTURES [options]        prints Tak's place and the state of the actors (state.h) every 30 pictures
//   level_run IMAGE --disc                          converts every chunk of the disc and compares it with the console's bytes
// Options:
//   --input KIND SEED       the game's own main, with its threads, from the start of the program: PICTURES counts retraces then; exits and triggers end when the next level has run for a while, or there. KIND is idle, random,
//                           walk, mash, tour, scenes, deaths, exits or triggers (input.h); a number alone is the seed of random. Without --input only the world is updated, picture by picture
//   --actors FROM TO        every actor with all digits in these pictures, to find where two runs part
//   --heap-fill BYTE        value of new memory
//   --functions FILE        collision and animation of fixed inputs, for a comparison with the translated functions
//   --scripts NAMES FILE    log of the native functions that scripts call; NAMES is natives.tsv of the reference
//   --seeds DUMP RETRACE    random numbers and clock from a memory dump of the reference
//   --compare DUMP          the loaded chunks against a memory dump of the reference
//   --dump PICTURE FILE     writes the arena at a picture and stops
//   --saves PICTURE         saves and restores all actors at a picture; without --input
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
#include "sdk/os_thread.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include "tests/actors/save_records.h"
#include "tests/data/disc_chunks.h"
#include "tests/levels/exits.h"
#include "tests/levels/input.h"
#include "tests/levels/probes.h"
#include "tests/levels/state.h"
#include "tests/levels/views.h"
#include <chrono>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>

extern "C" S32 gSkipTitle;
extern "C" int Game__Main(int argc, char** argv);

namespace {
struct Options {
    const char* image = 0;
    const char* level = "ST1D1";
    int pictures = 0;
    bool disc = false;
    InputKind input = INPUT_NONE;
    U32 seed = 0;
    int actorsFrom = 0, actorsTo = -1;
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
    fprintf(stderr, "level_run: %s\nusage: level_run IMAGE LEVEL PICTURES [--input KIND SEED] [--actors FROM TO] [--heap-fill BYTE] [--functions FILE] [--scripts NAMES FILE]\n"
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
        else if (a == "--input") {
            const char* kind = next();
            o.input = isdigit(*kind) ? INPUT_RANDOM : Input__Kind(kind);
            if (o.input == INPUT_NONE) Usage(("there is no input " + std::string(kind) + ", only idle, random, walk, mash, tour, scenes, deaths, exits and triggers").c_str());
            o.seed = strtoul(isdigit(*kind) ? kind : next(), 0, 0);
        }
        else if (a == "--actors") { o.actorsFrom = atoi(next()); o.actorsTo = atoi(next()); }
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

Options sOptions;
double sStart;

[[noreturn]] void Finish(double since)
{
    State__Summary();
    printf("%d pictures in %.0f ms, %d addresses outside of the heap in cells\n", sOptions.pictures, Now() - since, gOutsideCount);
    Heap__Report();
    Heap__Check();
    if (sOptions.compare) DiscChunks__Compare(sOptions.compare);
    NullFunctions__Report();
    if (*Exits__NotLeft()) printf("stuck in %s, whose scripts did not lead to another level\n", Exits__NotLeft());
    printf("finished\n");
    fflush(stdout);
    _exit(0);       // the game never destroys its global objects
}

// Before anything else happens in a retrace, as in the lines of the reference.
void OnRetrace()
{
    int now = (int)gRetraces;
    static bool started;                    // later the game may go back to its menu
    if (gWorld) started = true;
    if (gGame && !started) gGame->setup.state = SETUP_LEVEL;        // no title: straight into the level
    if (now == sOptions.dumpPicture) Dump(sOptions.dumpFile);
    if (now % 30 == 0) State__Print(now);
    Views__Check(now);
    if (now >= sOptions.actorsFrom && now <= sOptions.actorsTo) State__PrintActors(now);
    if (now >= sOptions.pictures || ((sOptions.input == INPUT_EXITS || sOptions.input == INPUT_TRIGGERS) && Exits__Done(now))) Finish(sStart);
}

[[noreturn]] void Play(char* program)
{
    gLevelRequest.level = CGameMgr__FindLevel(0, sOptions.level);
    if (gLevelRequest.level < 0) Usage(("the game has no level " + std::string(sOptions.level)).c_str());
    Input__Begin(sOptions.input, sOptions.seed);
    gPadSource = Input__Read;
    gLookSource = Input__Look;
    Retrace__On(kRetraceTest, OnRetrace);
    sStart = Now();
    static char* game[] = { program, 0 };
    Threads__Run([] { Game__Main(1, game); });          // on a stack in the arena, whose objects scripts can name
    fprintf(stderr, "level_run: the game has left its main or asked for a reset at retrace %lld, before the last one.\n", gRetraces);
    _exit(1);
}
}

int main(int argc, char** argv)
{
    UnitOrder__Check();
    const Options& o = sOptions = Parse(argc, argv);
    setvbuf(stdout, 0, _IONBF, 0);
    Disc__Open(o.image);
    gSkipTitle = 1;
    if (o.disc) _exit(DiscChunks__Test() ? 0 : 1);
    if (o.scriptLog) Probes__LogScripts(o.scriptNames, o.scriptLog);
    if (o.input) Play(argv[0]);
    DiscChunks__Watch();
    EngineBase__InitializeSystem(gEngine, 1, argv);
    double t0 = Now();
    int ok = gEngine->Init("");
    double t1 = Now();
    printf("engine started: %d; %d reads, %.1f MB\n", ok, gDiscReads, gDiscBytes / 1e6);
    gLevelRequest.level = CGameMgr__FindLevel(gGame, o.level);
    gGame->setup.state = SETUP_LEVEL;
    printf("level %s: %d\n", o.level, gLevelRequest.level);
    if (o.seeds) DiscChunks__Seeds(o.seeds, o.seedRetrace);
    gGame->SetMode(CGameMgr::kLevel);
    CWorld* world = (CWorld*)gGame->nextState;
    double t2 = Now();
    ok = world->Init();
    double t3 = Now();
    printf("world started: %d; %d reads, %.1f MB\n", ok, gDiscReads, gDiscBytes / 1e6);
    if (o.functions) Probes__Functions(o.functions);
    for (int i = 0; i < o.pictures; i++) {
        if (i == o.dumpPicture) Dump(o.dumpFile);
        if (i == o.savePicture && SaveRecords__Test()) _exit(1);
        gTime.Tick();
        world->Update();
        if (i % 30 == 0) State__Print(i);
        if (i >= o.actorsFrom && i <= o.actorsTo) State__PrintActors(i);
    }
    printf("start %.0f ms, level %.0f ms\n", t1 - t0, t3 - t2);
    Finish(t3);
}
