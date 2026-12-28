// Runs the game from its own main with an input tape in place of the controllers, without a window, and writes what the reference writes about itself
// (reference/README.md), so that a run can be compared with it and with a second run.
//   tape_run IMAGE TAPE LAST_RETRACE OUT [options]          OUT/state.tsv: a line for each retrace, OUT/files.tsv: for each operation of the disc
// TAPE is a file, or random:SEED for sticks and buttons by chance, or mouse:SEED for these and a mouse that looks around, and points and clicks in the menus.
// Options:
//   --level LEVEL           starts in this level instead of with the title
//   --goto LEVEL RETRACE    changes to a level at this retrace, as the reference does; a warp is not on the tape
//   --record FILE           writes what the game got from the controllers as a new tape
//   --view FILE             a line for each retrace: the place of the first player's camera and the direction of its view, the place of the player, the heading that he turns to, and whether he can act
//   --hash EVERY            OUT/hash.tsv: a hash of the arena every so many retraces. Equal only without address randomisation (setarch -R)
//   --retrace-every POLLS   retraces also come in the middle of things, after so many polls (sdk/os_time.h), so that threads change there
//   --real                  the clock of the host instead of the counted one: the run takes as long as on the console and is never the same twice
//   --sound FILE            a .wav file of all that is played
//   --sound-ahead           what a player's program plays while the game stands still, against what the game then makes (sound_ahead_check.h)
//   --movies HOW            decoded, blank or skipped (tests/movies/show_movies.h); without it there are none
//   --card FILE             this memory card is in the slot (sdk/card.h); without it the slot is empty, as on the tapes of the reference
//   --no-disc R-R           the disc image cannot be read from the first retrace up to the second (tests/disc/removable_image.h)
//   --heap-fill BYTE        the value of new memory, 0 without this option; it must not change the run
//   --gaps MS               prints each stretch of this length in which no thread could change and no callback come
// tape_run_logged is the same with the logged units of the game (tests/scripts), but writes no script log, and has
//   --old-memory N,N=P,...  what the console's memory held for these enemies after the warp (tests/scripts/old_memory.py)
#include "game/functions.h"
#include "game/avatar.h"
#include "game/avatar_modes.h"
#include "game/camera.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/world.h"
#include "port/arena.h"
#include "data/heap.h"
#include "probe/unit_order.h"
#include "sdk/card.h"
#include "sdk/dvd.h"
#include "sdk/null_functions.h"
#include "sdk/os_thread.h"
#include "sdk/os_time.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include "sound_ahead_check.h"
#include "sound_file.h"
#include "state_line.h"
#include "tests/disc/removable_image.h"
#include "tests/movies/show_movies.h"
#ifdef WITH_SCRIPT_LOG
#include "tests/scripts/old_memory.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>

extern "C" int Game__Main(int argc, char** argv);
extern "C" S32 gSkipTitle;

namespace {
struct Options {
    const char* image = 0;
    const char* tape = 0;
    const char* out = 0;
    int last = 0;
    const char* start = 0;
    const char* level = 0;
    int warp = -1;
    const char* record = 0;
    const char* card = 0;
    int hashEvery = 0;
    int retraceEvery = 0;
    bool real = false;
    double gaps = 0;
    const char* sound = 0;
    bool soundAhead = false;
    const char* view = 0;
    const char* oldMemory = "";
} sOptions;
InputTape sTape, sRecorded;
U32 sSeed;
FILE* sState;
FILE* sHash;
FILE* sView;

[[noreturn]] void Fail(const std::string& why) { fprintf(stderr, "tape_run: %s\n", why.c_str()); _exit(2); }

void Parse(int argc, char** argv)
{
    Options& o = sOptions;
    int place = 0;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&] { if (++i == argc) Fail("a value is missing behind " + a); return argv[i]; };
        if (a == "--level") o.start = next();
        else if (a == "--goto") { o.level = next(); o.warp = atoi(next()); }
        else if (a == "--record") o.record = next();
        else if (a == "--card") o.card = next();
        else if (a == "--heap-fill") gHeapFill = atoi(next());
        else if (a == "--view") o.view = next();
        else if (a == "--hash") o.hashEvery = atoi(next());
        else if (a == "--retrace-every") o.retraceEvery = atoi(next());
        else if (a == "--real") o.real = true;
        else if (a == "--movies") { std::string how = next(); if (!ShowMovies__Set(how)) Fail("--movies wants decoded, blank or skipped, not " + how); }
        else if (a == "--no-disc") { if (!RemovableImage__Set(next())) Fail("--no-disc wants two retraces with a - between them"); }
        else if (a == "--gaps") o.gaps = atof(next());
        else if (a == "--sound") o.sound = next();
        else if (a == "--sound-ahead") o.soundAhead = true;
#ifdef WITH_SCRIPT_LOG
        else if (a == "--old-memory") o.oldMemory = next();
#endif
        else if (a[0] == '-') Fail("unknown option " + a);
        else if (place == 0) { o.image = argv[i]; place++; }
        else if (place == 1) { o.tape = argv[i]; place++; }
        else if (place == 2) { o.last = atoi(argv[i]); place++; }
        else if (place == 3) { o.out = argv[i]; place++; }
        else Fail("one argument too many: " + a);
    }
    if (!o.out || o.last <= 0) Fail("usage: tape_run IMAGE TAPE LAST_RETRACE OUT [--level LEVEL] [--goto LEVEL RETRACE] [--record FILE] [--view FILE] [--hash EVERY]\n       [--retrace-every POLLS] [--real] [--card FILE] [--no-disc R-R] [--heap-fill BYTE] [--gaps MS] [--sound FILE] [--sound-ahead]");
}

// Another direction and other buttons every 15 readings, START now and then.
void RandomPads(PadState* pads)
{
    static int reading;
    static PadState now;
    auto next = [] { sSeed = sSeed * 1103515245u + 12345u; return sSeed >> 16 & 0x7FFF; };
    if (reading++ % 15 == 0) {
        now.stickX = (int)(next() % 201) - 100;
        now.stickY = (int)(next() % 201) - 100;
        now.button = next() % 3 ? 0 : 1 << (8 + next() % 4);
        if (next() % 50 == 0) now.button = 0x1000;
    }
    Pads__SetIdle(pads);
    pads[0] = now;
}

// Turns the view for a while, at another speed each time, and rests.
void RandomLooks(PadLook* looks)
{
    static int reading;
    static PadLook now;
    static U32 seed = sSeed ^ 0x5A5A;
    auto next = [] { seed = seed * 1103515245u + 12345u; return (int)(seed >> 16 & 0x7FFF); };
    if (reading++ % 24 == 0) now = next() % 3 ? PadLook{ (S16)(next() % 1601 - 800), (S16)(next() % 601 - 300) } : PadLook();
    memset(looks, 0, InputTape::kPorts * sizeof(PadLook));
    looks[0] = now;
}

// Goes to some place in the middle of the screen, where the windows are, and clicks there now and then.
void RandomPoint(PadPoint* point)
{
    static int reading;
    static U32 seed = sSeed ^ 0xA5A5;
    auto next = [] { seed = seed * 1103515245u + 12345u; return (int)(seed >> 16 & 0x7FFF); };
    *point = PadPoint();
    if (reading++ % 12) return;
    *point = { (S16)(16 * (120 + next() % 400)), (S16)(16 * (40 + next() % 420)), (U8)(next() % 2 ? PadPoint::kMoved : PadPoint::kMoved | PadPoint::kClicked), 0 };
}

int FindLevel(const char* name)
{
    int level = CGameMgr__FindLevel(gGame, name);
    if (level < 0) Fail(std::string("the game has no level ") + name);
    return level;
}

FILE* Create(const char* name, const char* head)
{
    std::string path = std::string(sOptions.out) + "/" + name;
    FILE* f = fopen(path.c_str(), "w");
    if (!f) Fail(path + " cannot be written. The folder has to be there.");
    fprintf(f, "%s\n", head);
    return f;
}

__attribute__((no_sanitize("address"))) void WriteHash()        // it reads freed memory as well
{
    enum { kWords = (40 << 20) / 8 };       // the game uses 26 MB at most
    const unsigned long long* words = (const unsigned long long*)gArena;
    unsigned long long h = 1469598103934665603ull;
    for (int i = 0; i < kWords; i++) {
        h = (h ^ words[i]) * 1099511628211ull;
        h ^= h >> 29;
    }
    fprintf(sHash, "%lld\t%016llx\n", gRetraces, h);
}

[[noreturn]] void End()
{
    bool good = !fclose(sState) && (!sView || !fclose(sView)) && (!sHash || !fclose(sHash)) && SoundFile__Close();
    if (!good) Fail("the files could not be written to their end");
    if (sOptions.record) {
        std::string error = sRecorded.Save(sOptions.record);
        if (!error.empty()) Fail(error);
    }
    NullFunctions__Report();
    Heap__Report();
    if (sOptions.soundAhead && !sound_ahead_check::End()) Fail("the sound ahead is not that of the game");
    printf("finished\n");
    fflush(stdout);
    _exit(0);       // the game never destroys its global objects
}

void WriteView()
{
    const CAvatar* player = gWorld ? gWorld->GetPlayer(0) : 0;
    if (!player || !player->camera) return;
    const CCameraMgr& camera = *player->camera;
    const AvatarModeRoam& roam = *(const AvatarModeRoam*)(AvatarMode*)player->modes[AVATAR_MODE_ROAM];
    const Vec3f& at = player->CActor::pos;
    fprintf(sView, "%lld\t%d\t%d\t%.4f\t%.4f\t%.4f\t%.5f\t%.5f\t%.5f\t%.4f\t%.4f\t%.4f\t%.5f\t%d\n", gRetraces, (int)camera.stack.cur->GetType(), (int)player->mode, camera.pos.x, camera.pos.y, camera.pos.z,
        -camera.rot.m[6], -camera.rot.m[7], -camera.rot.m[8], at.x, at.y, at.z, roam.goalYaw, CAvatar__IsControlEnabled((CAvatar*)player));
}

void OnRetrace()
{
    StateLine__Write(sState);
    if (sView) WriteView();
    if (sHash && gRetraces % sOptions.hashEvery == 0) WriteHash();
    ShowMovies__Write(sOptions.out);
    if (gGame && !gShowMovies) gGame->idleTime = 0;         // the title screen starts no movies by itself
    if (gGame && !gWorld && sOptions.start) gGame->setup.state = SETUP_LEVEL;
    if (gRetraces == sOptions.warp) {
        if (!gWorld) Fail("there is no world yet at the retrace of --goto");
        int level = FindLevel(sOptions.level);
        SaveGame__CancelRestore(gGame->saveGame, level);
        CWorld__StartVolumeFade(gWorld, 1, 0.75f);
        CWorld__ChangeLevel(gWorld, level, 0);
    }
    if (gRetraces == sOptions.last) End();
}
}

int main(int argc, char** argv)
{
#if defined(__x86_64__) && defined(__linux__)
    // The C library leaves its stack protector, a new number in every process, on the stacks in the arena; with a fixed one --hash can compare them.
    // No function that is running now returns.
    asm volatile("movq $0, %fs:0x28");
#endif
    UnitOrder__Check();
    Parse(argc, argv);
    setvbuf(stdout, 0, _IOLBF, 0);
    const bool withMouse = !strncmp(sOptions.tape, "mouse:", 6);
    if (withMouse || !strncmp(sOptions.tape, "random:", 7)) {
        sSeed = strtoul(strchr(sOptions.tape, ':') + 1, 0, 0);
        gPadSource = RandomPads;
        if (withMouse) { gLookSource = RandomLooks; gPointSource = RandomPoint; }
    } else {
        std::string error = sTape.Load(sOptions.tape);
        if (!error.empty()) Fail(error);
        Pad__Play(&sTape);
    }
#ifdef WITH_SCRIPT_LOG
    if (std::string error = OldMemory__Set(sOptions.oldMemory, sOptions.warp); !error.empty()) Fail(error);
#endif
    Disc__Open(sOptions.image);
    if (!gShowMovies) Disc__HideMovies();
    if (sOptions.card) {
        std::string error = Card__Insert(sOptions.card);
        if (!error.empty()) Fail(error);
    }
    sState = Create("state.tsv", STATE_LINE_HEAD);
    DiscLog__Open(Create("files.tsv", DISC_LOG_HEAD));
    if (sOptions.hashEvery > 0) sHash = Create("hash.tsv", "retrace\tarena");
    if (sOptions.view) {
        sView = fopen(sOptions.view, "w");
        if (!sView) Fail(std::string(sOptions.view) + " cannot be written");
        fprintf(sView, "retrace\tcamera\tmode\teye x\ty\tz\tview x\ty\tz\tplayer x\ty\tz\tgoal\tcontrol\n");
    }
    if (sOptions.record) Pad__Record(&sRecorded);
    if (sOptions.sound && !SoundFile__Open(sOptions.sound)) Fail(std::string(sOptions.sound) + " cannot be written");
    if (sOptions.soundAhead) sound_ahead_check::Start();
    Retrace__On(kRetraceTest, OnRetrace);
    if (sOptions.start) {
        gSkipTitle = 1;
        gLevelRequest.level = FindLevel(sOptions.start);
    }
    if (sOptions.retraceEvery) Time__RetraceEvery(sOptions.retraceEvery);
    if (sOptions.real) Time__UseHostClock();
    if (sOptions.gaps > 0) Threads__WatchGaps(sOptions.gaps);
    Threads__Run([] {
        static char name[] = "tak2";
        char* arguments[] = { name, 0 };
        Game__Main(1, arguments);
    });
    Fail("the game has left its main or asked for a reset, before the last retrace");
}
