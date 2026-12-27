// The program for a player: jibolba [IMAGE] [options]. It needs none of them: src/shell/start finds the disc image and has the options that are not here (--help).
//   --mute                  no sound
// For tests, always with --folder, or the player's own settings and saves are used:
//   --headless              no window, no sound, no questions; everything else is the same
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
#include "data/chunk_converter.h"
#include "input.h"
#include "pace.h"
#include "probe/unit_order.h"
#include "sdk/ai.h"
#include "sdk/dvd.h"
#include "sdk/os_system.h"
#include "sdk/os_thread.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include "sound_device.h"
#include "start/app.h"
#include "tests/tape/sound_file.h"
#include "window.h"
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

extern "C" int Game__Main(int argc, char** argv);
extern "C" S32 gSkipTitle;

namespace {
const char* sStart;
const char* sLevel;
int sWarp = -1, sLast = -1;
InputTape sTape;
bool sInput;
FILE* sLog;

[[noreturn]] void Fail(const std::string& why)
{
    app::Tell(why);
    app::End(2);
}

int FindLevel(const char* name)
{
    int level = CGameMgr__FindLevel(gGame, name);
    if (level < 0) Fail(std::string("the game has no level ") + name);
    return level;
}

// The objects of the game must not be destroyed behind the window and the threads of others, so the program always leaves by _exit.
void CloseAll()
{
    sound::Close();
    if (sInput) input::Stop();
    window::Close();
    if (!SoundFile__Close()) fprintf(stderr, "The file of --sound-file could not be written to its end.\n");
    if (sLog) fclose(sLog);
}
[[noreturn]] void Quit()
{
    CloseAll();
    app::End(0);
}

// The data of a level is damaged: the message is one for the player (src/data/chunk_converter.cpp).
std::string sDamage;
void OnDamage(const char* message)
{
    sDamage = message;
    Threads__OnHostStack([] {
        CloseAll();
        app::Tell(sDamage);
        app::End(1);
    });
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
    std::vector<std::string> options;
    int exitCode;
    if (!app::Start(platform::Arguments(argc, argv), &options, &exitCode)) app::End(exitCode);
    gx_main::Settings settings;
    settings.wait_for_pipelines = true;
    bool mute = false;
    const char* soundDriver = 0;
    for (size_t i = 0; i < options.size(); i++) {
        const std::string& a = options[i];
        auto next = [&] { if (++i == options.size()) Fail("Something is missing behind the option " + a + "."); return options[i].c_str(); };
        if (a == "--headless") settings.headless = true;
        else if (a == "--mute") mute = true;
        else if (a == "--sound-driver") soundDriver = next();
        else if (a == "--sound-file") { if (!SoundFile__Open(next())) Fail(options[i] + " cannot be written."); }
        else if (a == "--tape") {
            std::string error = sTape.Load(next());
            if (!error.empty()) Fail(error);
            Pad__Play(&sTape);
        }
        else if (a == "--level") sStart = next();
        else if (a == "--goto") { sLevel = next(); sWarp = atoi(next()); }
        else if (a == "--until") sLast = atoi(next());
        else if (a == "--pace-log") { sLog = fopen(next(), "w"); if (!sLog) Fail(options[i] + " cannot be written."); }
        else Fail("The option " + a + " is not known. --help lists them all.");
    }
    int width = 640, height = 480;
    app::PlayerSettings().Size("window", &width, &height);
    settings.width = width;
    settings.height = height;
    settings.full_screen = app::PlayerSettings().IsOn("fullscreen");
    settings.folder = app::Folders().cache.c_str();
    Disc__HideMovies();
    gChunkFault = OnDamage;
    if (!window::Open(settings)) {
        app::Tell("The game cannot start: no graphics card was found that it can use (Vulkan, Metal or Direct3D 12). A newer graphics driver may help.");
        app::End(1);
    }
    window::OnQuit(Quit);
    if (!settings.headless && sTape.records.empty()) {
        input::Start();
        input::Connect();
        window::OnEvent(input::OnEvent);
        window::OnRest(input::Rest);
        sInput = true;
    }
    window::OnFullScreen([](bool on) { app::PlayerSettings().Set("fullscreen", on ? "on" : "off"); });
    // On the console this is a setting of its own menu, which the game changes too.
    gStereo = app::PlayerSettings().Get("sound") == "stereo";
    gOnStereo = [](bool stereo) { app::PlayerSettings().Set("sound", stereo ? "stereo" : "mono"); };
    if (!mute && (!settings.headless || soundDriver)) {
        sound::Open(soundDriver);          // without a device now, there may be one later
        Ai__AddSink(sound::Play);
        window::OnEvent(sound::OnEvent);
        window::OnRest(sound::Rest);
    }
    pace::Log(sLog);
    pace::Start();
    Retrace__On(kRetraceTest, OnRetrace);
    if (sStart) {
        gSkipTitle = 1;
        gLevelRequest.level = FindLevel(sStart);
    }
    GameEnd end = Threads__Run([] {
        static char name[] = "tak2";
        char* arguments[] = { name, 0 };
        Game__Main(1, arguments);
    });
    CloseAll();
    if (end == GameEnd::kRestart) app::Restart();
    app::End(0);
}
