// The program for a player: jibolba IMAGE [options]
//   --full-screen           starts without a frame
//   --size WIDTH HEIGHT     of the window, default 960 720
//   --cache FOLDER          for compiled pipelines; must exist
//   --mute                  no sound
// For tests:
//   --headless              no window and no sound; everything else is the same
//   --sound-driver NAME     SDL's driver for the sound, also with --headless: dummy, or disk, which writes to $SDL_AUDIO_DISK_OUTPUT_FILE what the device gets
//   --sound-file FILE       a .wav file of what the game plays
//   --tape FILE             plays recorded input (sdk/input_tape.h) in place of the controllers
//   --level LEVEL           starts in this level instead of with the title
//   --goto LEVEL RETRACE    changes to a level at this retrace
//   --until RETRACE         ends there, and prints how the pictures and the sound came
//   --pace-log FILE         a line for each picture (pace.h)
#include "game/functions.h"
#include "game/game_mgr.h"
#include "game/world.h"
#include "pace.h"
#include "probe/unit_order.h"
#include "sdk/ai.h"
#include "sdk/dvd.h"
#include "sdk/os_thread.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include "sound_device.h"
#include "tests/scripts/silent_voices.h"
#include "tests/tape/sound_file.h"
#include "window.h"
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>

extern "C" int Game__Main(int argc, char** argv);
extern "C" S32 gSkipTitle;

namespace {
const char* sStart;
const char* sLevel;
int sWarp = -1, sLast = -1;
InputTape sTape;
FILE* sLog;

[[noreturn]] void Fail(const std::string& why) { fprintf(stderr, "jibolba: %s\n", why.c_str()); _exit(2); }

int FindLevel(const char* name)
{
    int level = CGameMgr__FindLevel(gGame, name);
    if (level < 0) Fail(std::string("the game has no level ") + name);
    return level;
}

// The objects of the game must not be destroyed behind the window and the threads of others, so the program always leaves by _exit.
[[noreturn]] void Quit()
{
    sound::Close();
    window::Close();
    if (!SoundFile__Close()) fprintf(stderr, "The file of --sound-file could not be written to its end.\n");
    if (sLog) fclose(sLog);
    fflush(stdout);
    _exit(0);
}

void OnRetrace()
{
    if (gGame && !gWorld && sStart) gGame->setup.state = SETUP_LEVEL;
    if (gRetraces == sWarp) {
        if (!gWorld) Fail("there is no world yet at the retrace of --goto");
        int level = FindLevel(sLevel);
        SaveGame__CancelRestore(gGame->saveGame, level);
        CWorld__StartVolumeFade(gWorld, 1, 0.75f);
        CWorld__ChangeLevel(gWorld, level, 0);
    }
    if (gRetraces == sLast) {
        pace::Counts c = pace::Read();
        printf("%lld pictures, %lld late, delay %.1f ms, %.1f ms lost, %.1f ms at rest\n", c.pictures, c.late, c.delay, c.lost / 1e6, c.rested / 1e6);
        SoundQueue::Counts s = sound::Read();
        printf("%.1f s of sound, %d gaps, %d ticks left out, %.1f ms wait, %.1f ms shall, speed %.4f\n", (double)s.played / SoundQueue::kPairsPerSecond, s.gaps, s.dropped, s.waiting * 1000, s.aim * 1000, s.speed);
        Threads__OnHostStack(Quit);
    }
}
}

int main(int argc, char** argv)
{
    UnitOrder__Check();
    if (argc < 2) Fail("usage: jibolba IMAGE [options]; src/shell/main.cpp lists them");
    gx_main::Settings settings;
    settings.width = 960;
    settings.height = 720;
    settings.wait_for_pipelines = true;
    bool mute = false;
    const char* soundDriver = 0;
    for (int i = 2; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&] { if (++i == argc) Fail("a value is missing behind " + a); return argv[i]; };
        if (a == "--full-screen") settings.full_screen = true;
        else if (a == "--size") { settings.width = atoi(next()); settings.height = atoi(next()); }
        else if (a == "--cache") settings.folder = next();
        else if (a == "--mute") mute = true;
        else if (a == "--sound-driver") soundDriver = next();
        else if (a == "--sound-file") { if (!SoundFile__Open(next())) Fail(std::string(argv[i]) + " cannot be written"); }
        else if (a == "--headless") settings.headless = true;
        else if (a == "--tape") {
            std::string error = sTape.Load(next());
            if (!error.empty()) Fail(error);
            Pad__Play(&sTape);
        }
        else if (a == "--level") sStart = next();
        else if (a == "--goto") { sLevel = next(); sWarp = atoi(next()); }
        else if (a == "--until") sLast = atoi(next());
        else if (a == "--pace-log") { sLog = fopen(next(), "w"); if (!sLog) Fail(std::string(argv[i]) + " cannot be written"); }
        else Fail("unknown option " + a);
    }
    Disc__Open(argv[1]);
    Disc__HideMovies();
    if (!window::Open(settings)) return 1;
    window::OnQuit(Quit);
    if (!mute && (!settings.headless || soundDriver)) {
        sound::Open(soundDriver);          // without a device now, there may be one later
        Ai__AddSink(sound::Play);
        window::OnEvent(sound::OnEvent);
        window::OnRest(sound::Rest);
    }
    pace::Log(sLog);
    pace::Start();
    Retrace__On(kRetraceTest, OnRetrace);
    SilentVoices__Start();
    if (sStart) {
        gSkipTitle = 1;
        gLevelRequest.level = FindLevel(sStart);
    }
    GameEnd end = Threads__Run([] {
        static char name[] = "tak2";
        char* arguments[] = { name, 0 };
        Game__Main(1, arguments);
    });
    if (end == GameEnd::kRestart) printf("The game asked for a restart, which is not there yet.\n");
    Quit();
}
