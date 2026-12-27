// Runs the game from its own main with an input tape, like tape_run, with Aurora behind its GX calls and without a window, and writes pictures.
//   picture_run IMAGE TAPE LAST_RETRACE OUT [options]       OUT/f01234.ppm: the first picture that the game ends at or after this retrace
//   --shots R,R,...         the retraces
//   --level LEVEL           starts in this level instead of with the title
//   --goto LEVEL RETRACE    changes to a level at this retrace, as the reference does
//   --size WIDTH HEIGHT     of the pictures, default 640 480
//   --cache FOLDER          for compiled pipelines; must exist
#include "game/functions.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/world.h"
#include "probe/unit_order.h"
#include "sdk/dvd.h"
#include "sdk/gx_main.h"
#include "sdk/null_functions.h"
#include "sdk/os_thread.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include <algorithm>
#include <chrono>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <time.h>
#include <unistd.h>
#include <vector>

extern "C" int Game__Main(int argc, char** argv);
extern "C" S32 gSkipTitle;

namespace {
const char* sStart;
const char* sLevel;
int sWarp = -1, sLast;
std::string sOut;
std::vector<int> sShots;
size_t sNext;
InputTape sTape;
int sPictures;

[[noreturn]] void Fail(const std::string& why) { fprintf(stderr, "picture_run: %s\n", why.c_str()); _exit(2); }

double Seconds(clockid_t clock) { timespec t; clock_gettime(clock, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

int FindLevel(const char* name)
{
    int level = CGameMgr__FindLevel(gGame, name);
    if (level < 0) Fail(std::string("the game has no level ") + name);
    return level;
}

void Write(const gx_main::Picture& picture, int retrace)
{
    char name[32];
    snprintf(name, sizeof(name), "/f%05d.ppm", retrace);
    FILE* out = fopen((sOut + name).c_str(), "wb");
    if (!out) Fail(sOut + name + " cannot be written. The folder has to be there.");
    fprintf(out, "P6\n%u %u\n255\n", picture.width, picture.height);
    for (size_t i = 0; i < picture.rgba.size(); i += 4) fwrite(&picture.rgba[i], 1, 3, out);
    fclose(out);
}

void OnEndPicture()
{
    if (sNext < sShots.size() && gRetraces >= sShots[sNext]) {
        gx_main::Picture picture;
        if (!gx_main::EndPictureAndRead(&picture)) Fail("a picture could not be read");
        Write(picture, sShots[sNext++]);
    } else gx_main::EndPicture();
    static double wall, cpu;
    if (sPictures++ % 100 == 0) {
        double w = Seconds(CLOCK_MONOTONIC), c = Seconds(CLOCK_PROCESS_CPUTIME_ID);
        gx_main::Counters n = gx_main::LastPicture();
        printf("retrace %lld, picture %d: %u draws, %u joined, vertices %u, indices %u, uniforms %u, arrays %u, textures %u bytes; %.2f ms and %.2f ms of processor time for each of the last 100\n",
            gRetraces, sPictures, n.draws, n.merged_draws, n.vertex_bytes, n.index_bytes, n.uniform_bytes, n.storage_bytes, n.texture_bytes, (w - wall) * 10, (c - cpu) * 10);
        wall = w;
        cpu = c;
    }
    if (!gx_main::BeginPicture()) Fail("a picture was not begun");
}

void OnRetrace()
{
    if (gGame) gGame->idleTime = 0;         // the title screen starts no movies by itself
    if (gGame && !gWorld && sStart) gGame->setup.state = SETUP_LEVEL;
    if (gRetraces == sWarp) {
        if (!gWorld) Fail("there is no world yet at the retrace of --goto");
        int level = FindLevel(sLevel);
        SaveGame__CancelRestore(gGame->saveGame, level);
        CWorld__StartVolumeFade(gWorld, 1, 0.75f);
        CWorld__ChangeLevel(gWorld, level, 0);
    }
    if (gRetraces == sLast) {
        NullFunctions__Report();
        printf("finished after %d pictures\n", sPictures);
        fflush(stdout);
        _exit(0);
    }
}
}

int main(int argc, char** argv)
{
    UnitOrder__Check();
    setvbuf(stdout, 0, _IOLBF, 0);
    if (argc < 5) Fail("usage: picture_run IMAGE TAPE LAST_RETRACE OUT [--shots R,R] [--level LEVEL] [--goto LEVEL RETRACE] [--size WIDTH HEIGHT] [--cache FOLDER]");
    sLast = atoi(argv[3]);
    sOut = argv[4];
    gx_main::Settings settings;
    settings.headless = settings.wait_for_pipelines = true;
    for (int i = 5; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&] { if (++i == argc) Fail("a value is missing behind " + a); return argv[i]; };
        if (a == "--level") sStart = next();
        else if (a == "--goto") { sLevel = next(); sWarp = atoi(next()); }
        else if (a == "--size") { settings.width = atoi(next()); settings.height = atoi(next()); }
        else if (a == "--cache") settings.folder = next();
        else if (a == "--shots") {
            for (char* p = next(); *p; ) { sShots.push_back(strtol(p, &p, 10)); if (*p == ',') p++; else if (*p) Fail("--shots wants numbers"); }
            std::sort(sShots.begin(), sShots.end());
        } else Fail("unknown option " + a);
    }
    std::string error = sTape.Load(argv[2]);
    if (!error.empty()) Fail(error);
    Pad__Play(&sTape);
    Disc__Open(argv[1]);
    Disc__HideMovies();
    if (!gx_main::Start(settings) || !gx_main::BeginPicture()) return 1;
    gx_main::OnEndPicture(OnEndPicture);
    Retrace__On(kRetraceTest, OnRetrace);
    if (sStart) {
        gSkipTitle = 1;
        gLevelRequest.level = FindLevel(sStart);
    }
    Threads__Run([] {
        static char name[] = "tak2";
        char* arguments[] = { name, 0 };
        Game__Main(1, arguments);
    });
    Fail("the game has left its main or asked for a reset, before the last retrace");
}
