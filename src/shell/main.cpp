// The program for a player: jibolba [IMAGE] [options]. It needs none of them: src/shell/start finds the disc image and has the options that are not here (--help).
//   --mute                  no sound
//   --import-save FILE      copies a saved game out of a .gci file onto the memory card
// For tests, always with --folder, or the player's own settings and saves are used:
//   --headless              no window, no sound, no questions; everything else is the same
//   --sound-driver NAME     SDL's driver for the sound, also with --headless: dummy, or disk, which writes to $SDL_AUDIO_DISK_OUTPUT_FILE what the device gets
//   --sound-heard FILE      also with --headless: a device that nobody hears, and what it gets (sound::OpenTest)
//   --sound-file FILE       a .wav file of what the game plays
//   --tape FILE             plays recorded input (sdk/input_tape.h) in place of the controllers. Without --card the slot of the memory card is then empty, as on the tapes of the reference
//   --record FILE           writes what the player did with controllers, keyboard and mouse as such a tape
//   --movies                the tape was recorded with movies; otherwise there are none while a tape plays
//   --card FILE             another file for the memory card
//   --pick FILE             what the player picks when the program asks for a file, in place of the system's window
//   --level LEVEL           starts in this level instead of with the title
//   --goto LEVEL RETRACE    changes to a level at this retrace
//   --state FILE            a line of state for each retrace, as tape_run writes it
//   --at RETRACE ACTION     something happens to the window (window::Act): 800x600, full-screen, hide+1500+show (with 1500 ms in between), ...
//   --slow-disc MS          each part of the image that was not read before takes so long, as on a drive that is asleep or busy
//   --until RETRACE         ends there, and prints how the pictures and the sound came
//   --pace-log FILE         a line for each picture (pace.h)
#include "game/functions.h"
#include "game/game_mgr.h"
#include "game/world.h"
#include "data/chunk_converter.h"
#include "file_dialog.h"
#include "input.h"
#include "options/options.h"
#include "pace.h"
#include "picture_options.h"
#include "player_log.h"
#include "player_options.h"
#include "port/host_words.h"
#include "port/main_menu_logo.h"
#include "port/main_menu_ring.h"
#include "port/options.h"
#include "probe/unit_order.h"
#include "save_options.h"
#include "sdk/ai.h"
#include "sdk/bink.h"
#include "sdk/card.h"
#include "sdk/dvd.h"
#include "sdk/os_thread.h"
#include "sdk/os_time.h"
#include "sdk/pad.h"
#include "sdk/sound_ahead.h"
#include "sdk/vi.h"
#include "sound_device.h"
#include "start/app.h"
#include "tests/disc/slow_image.h"
#include "tests/tape/sound_file.h"
#include "tests/tape/state_line.h"
#include "window.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

extern "C" int Game__Main(int argc, char** argv);
extern "C" S32 gSkipTitle;

namespace {
const char* sStart;
const char* sLevel;
int sWarp = -1, sLast = -1;
InputTape sTape, sRecorded;
const char* sRecord;
bool sInput;
FILE* sLog;
FILE* sState;
struct Action { int retrace; std::string what; };
std::vector<Action> sActions;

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
    player_log::End();
    sound::Close();
    if (sInput) input::Stop();
    window::Close();
    if (sRecord) if (const std::string error = sRecorded.Save(sRecord); !error.empty()) fprintf(stderr, "%s\n", error.c_str());
    if (const std::string lost = Card__Finish(); !lost.empty()) app::Tell(lost);
    if (!SoundFile__Close()) fprintf(stderr, "The file of --sound-file could not be written to its end.\n");
    if (sLog) fclose(sLog);
    if (sState) fclose(sState);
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

FILE* OpenForWriting(const char* name)
{
    FILE* file = fopen(name, "w");
    if (!file) Fail(std::string(name) + " cannot be written.");
    setvbuf(file, 0, _IOLBF, 0x10000);
    return file;
}

// As the setting says, from the next movie on.
// Without the decoder there is nothing to choose, and no movie.
void UseMovies()
{
    static const MovieDecoderMaker decoder = MovieDecoder__Find();
    if (decoder) options::Provide("movies", [](const char* value) { Movies__Use(!strcmp(value, "on") ? decoder : 0); });
}

void OnRetrace()
{
    player_log::Retrace();
    if (sState) StateLine__Write(sState);
    for (const Action& a : sActions) if (gRetraces == a.retrace && !window::Act(a.what)) Fail("Nothing called " + a.what + " can happen to the window.");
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
        printf("%lld pictures, %lld in between, %lld late, delay %.1f ms, %.1f ms lost, %.1f ms at rest\n", c.pictures, c.between, c.late, c.delay, c.beat.lost / 1e6, c.rested / 1e6);
        printf("%.1f ms waited for the disc, %.1f of them for music, voices, movies and cutscenes\n", gDiscTime / 1e6, gDiscPiecesTime / 1e6);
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
    settings.pipelines = gx_main::Settings::kWaitForList;
    settings.prompt = true;
    bool movies = false;
    bool mute = false;
    const char* soundDriver = 0;
    const char* heard = 0;
    std::string card, import;
    for (size_t i = 0; i < options.size(); i++) {
        const std::string& a = options[i];
        auto next = [&] { if (++i == options.size()) Fail("Something is missing behind the option " + a + "."); return options[i].c_str(); };
        if (a == "--headless") settings.headless = true;
        else if (a == "--mute") mute = true;
        else if (a == "--card") card = next();
        else if (a == "--import-save") import = next();
        else if (a == "--pick") file_dialog::AnswerWith(next());
        else if (a == "--sound-driver") soundDriver = next();
        else if (a == "--sound-heard") heard = next();
        else if (a == "--sound-file") { if (!SoundFile__Open(next())) Fail(options[i] + " cannot be written."); }
        else if (a == "--tape") {
            std::string error = sTape.Load(next());
            if (!error.empty()) Fail(error);
            Pad__Play(&sTape);
        }
        else if (a == "--record") { sRecord = next(); Pad__Record(&sRecorded); }
        else if (a == "--movies") movies = true;
        else if (a == "--level") sStart = next();
        else if (a == "--goto") { sLevel = next(); sWarp = atoi(next()); }
        else if (a == "--slow-disc") {
            SlowImage::Use(atoi(next()));
            const std::string error = Disc__TryOpen(std::string(Disc__Path()).c_str());
            if (!error.empty()) Fail(error);
        }
        else if (a == "--until") sLast = atoi(next());
        else if (a == "--pace-log") sLog = OpenForWriting(next());
        else if (a == "--state") { sState = OpenForWriting(next()); fputs(STATE_LINE_HEAD "\n", sState); }
        else if (a == "--at") { int retrace = atoi(next()); sActions.push_back({ retrace, next() }); }
        else Fail("The option " + a + " is not known. --help lists them all.");
    }
    int width = 640, height = 480;
    app::PlayerSettings().Size("window", &width, &height);
    settings.width = width;
    settings.height = height;
    settings.full_screen = app::PlayerSettings().IsOn("fullscreen");
    settings.folder = app::Folders().cache.c_str();
    const std::string graphics = app::PlayerSettings().Get("graphics");
    settings.graphics = graphics.c_str();
    if (!sTape.records.empty() && !movies) Disc__HideMovies();
    else UseMovies();
    if (sTape.records.empty()) Time__UseHostDate();
    if (!card.empty() || sTape.records.empty()) {
        if (card.empty()) card = app::CardFile();
        Card__WriteBehind();
        std::string problem = Card__Insert(card);
        if (problem.empty() && !import.empty()) problem = Card__Import(import);
        if (!problem.empty()) app::Tell(problem);
    }
    settings.msaa = (unsigned)app::PlayerSettings().Number("msaa");
    settings.look.anisotropy = (unsigned)app::PlayerSettings().Number("anisotropy");
    gChunkFault = OnDamage;
    if (!window::Open(settings)) {
        app::Tell("The game cannot start: no graphics card was found that it can use (Vulkan, Metal or Direct3D). A newer graphics driver may help.");
        app::End(1);
    }
    printf("Graphics: %s, %s\n", gx_main::Backend(), gx_main::Card().c_str());
    PictureOptions__Start();
    window::OnQuit(Quit);
    if (!settings.headless && sTape.records.empty()) {
        input::Start();
        input::Connect();
        window::OnEvent(input::OnEvent);
        window::OnRest(input::Rest);
        sInput = true;
    }
    file_dialog::Start();
    SaveOptions__Start(card);
    PlayerOptions__Start(Quit);
    if (!mute && (!settings.headless || soundDriver || heard)) {
        sound_ahead::Start();
        sound::Lend(sound_ahead::Next);
        if (!heard) sound::Open(soundDriver);          // without a device now, there may be one later
        else if (!sound::OpenTest(heard)) Fail(std::string(heard) + " cannot be written.");
        Ai__AddSink(sound::Play);
        window::OnEvent(sound::OnEvent);
        window::OnRest(sound::Rest);
    }
    gHostWords = gHostLogo = true;
    if (sTape.records.empty()) {
        gHostPauseOrder = true;
        gHostMainMenu = OptionsMenu__CanQuit();
    } else options::Load("main_menu", sTape.hasListMenu ? "list" : "ring");       // the one that it was recorded with, also on the pages of the menu
    Disc__StartReadingAhead();
    pace::Log(sLog);
    pace::Start();
    player_log::Start();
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
