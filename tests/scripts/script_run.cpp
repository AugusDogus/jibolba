// Plays a tape of the reference without a window and writes what the scripts of the game did, for a comparison with the reference (compare.py).
//   script_run IMAGE REFERENCE TAPE OUT [--level] [--last RETRACE] [--count RETRACE] [--sound] [--music] [--as-reference]
// REFERENCE is the folder of the reference ($REF of reference/README.md); OUT has to be there and gets script.tsv, state.tsv and events.tsv.
// Without --level the game's own main runs from the first retrace on, with the warp of the reference.
// --sound writes what is played to OUT/sound.wav, --music the music alone. --as-reference mixes the voices as the reference does (sdk/ax.h).
// --count writes how often each function was called in that retrace (counts.sh).
// --level starts the last level of the tape directly. What the time before it has left behind is taken from the reference's memory images, twice: when
// the archive of the level is in the memory, and at its first picture. It finds faults of a level even if the way to it is still different.
#include "game/functions.h"
#include "game/actor.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/scene.h"
#include "game/random.h"
#include "game/world.h"
#include "clib/rand.h"
#include "probe/unit_order.h"
#include "call_counts.h"
#include "script_log.h"
#include "sdk/ax.h"
#include "sdk/dvd.h"
#include "sdk/dvd_callbacks.h"
#include "sdk/null_functions.h"
#include "sdk/os_thread.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include "tests/tape/sound_file.h"
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>
#include <vector>

extern "C" { extern S32 gSkipTitle; extern volatile U32 gRetracesThisFrame; int Game__Main(int argc, char** argv); }

namespace {
std::string sReference, sTape, sLevel, sOut;
std::map<std::string, U32> sSymbols;
InputTape sPads;
long long sLast, sWarp = -1, sArchive;
[[noreturn]] void Fail(const std::string& text) { fprintf(stderr, "script_run: %s\n", text.c_str()); exit(2); }
FILE* Open(const std::string& path)
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) Fail(path + " cannot be read. Make the reference with reference/build.sh and reference/run.sh, or give the folder where it is.");
    return f;
}
void ReadSymbols()
{
    FILE* f = Open(sReference + "/bin/env/symbols.txt");
    char line[600], name[400];
    unsigned address;
    while (fgets(line, sizeof line, f)) if (sscanf(line, "%399s = %*[^:]:0x%x;", name, &address) == 2) sSymbols[name] = address;
    fclose(f);
}
// The last event of this kind in the reference: its retrace, and with an empty argument also that. -1 if there is none.
int FindEvent(const std::string& what, std::string& argument)
{
    FILE* f = Open(sReference + "/runs/" + sTape + "/events.tsv");
    char line[300], event[100], text[100];
    int retrace, found = -1;
    std::string last;
    while (fgets(line, sizeof line, f)) if (sscanf(line, "%d\t%99[^\t]\t%99[^\n]", &retrace, event, text) == 3 && what == event && (argument.empty() || argument == text)) { found = retrace; last = text; }
    fclose(f);
    if (found >= 0) argument = last;
    return found;
}

struct Image {
    FILE* file;
    explicit Image(const std::string& name) : file(Open(sReference + "/runs/" + sTape + "/dumps/" + name + ".mem")) {}
    ~Image() { fclose(file); }
    U32 At(U32 address)
    {
        U8 b[4];
        if (fseek(file, address - 0x7E000000u, SEEK_SET) || fread(b, 1, 4, file) != 4) Fail("a memory image of the reference is too short");
        return b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3];
    }
    U32 Symbol(const char* name)
    {
        auto it = sSymbols.find(name);
        if (it == sSymbols.end()) Fail(std::string("symbols.txt has no ") + name);
        return it->second;
    }
    U32 Word(const char* name, int offset = 0) { return At(Symbol(name) + offset); }
};

void Set(const char* name, U32& here, U32 there)
{
    if (here != there) printf("  %s was %08X, the reference has %08X\n", name, here, there);
    here = there;
}
void TakeOver(const std::string& event)
{
    Image image(event + "_" + sLevel);
    const long long before = gRetraces;
    gRetraces = FindEvent(event, sLevel);
    if (event == "update" && gRetraces != before) printf("  %lld retraces since the archive, the reference has %lld\n", before - sArchive, gRetraces - sArchive);
    sArchive = gRetraces;
    printf("%s %s, retrace %lld\n", event.c_str(), sLevel.c_str(), gRetraces);
    Set("gRandom", (U32&)gRandom.seed, image.Word("gRandom"));
    Set("particleRandom", (U32&)*ScriptLog__ParticleSeed(), image.Word("particleRandom"));
    Set("swooshRandom", (U32&)*ScriptLog__SwooshSeed(), image.Word("swooshRandom"));
    Set("rand", gRandNext, image.At(image.Word("_impure_ptr") + 0x58));
    Set("gActorSerial", (U32&)gActorSerial, image.Word("gActorSerial"));
    gRetracesThisFrame = image.Word("gRetracesThisFrame");
    gSceneMgr.frame = image.Word("gSceneMgr", 0x8C);        // what was drawn in the last picture is told by its number
    HOST_SIZE_CHECK(Clock, 0x4C);       // numbers only, so it is the same here
    for (int i = 0; i < (int)sizeof(Clock) / 4; i++) ((U32*)&gTime)[i] = image.Word("gTime", 4 * i);
}
void OnEvent(const std::string& what, const std::string& argument)
{
    if (argument == sLevel && (what == "archive" || what == "update")) TakeOver(what);
}

// CEnemy::Setup reads the enemy's state and phase before anything has set them (enemy_hits.cpp, CEnemy__SetState). The port gives it 0. On the console
// it is what the memory held before, and with state 0 and another phase the enemy does not begin. Only these have met with it on the tapes; their memory
// held an address or a decimal. tests/state/check.sh finds them in the memory images and prints them ("enemies do not begin at once"): after a new recording of
// the reference bring this list up to date.
const struct { const char* tape; int serial; } kNotBegun[] = { { "ST1D1", 300 }, { "ST2RAA", 336 }, { "ST2RAA", 338 }, { "ST2RAA", 343 }, { "ST2RAA", 344 }, { "ST2RAA", 352 }, { "ST2RAA", 361 }, { "ST2RAA", 370 }, { "ST2RAA", 377 } };

[[noreturn]] void End()
{
    ScriptLog__Stop();
    if (!SoundFile__Close()) Fail(sOut + "/sound.wav could not be written to its end");
    if (gCountedRetrace >= 0 && !CallCounts__Write((sOut + "/calls").c_str())) Fail(sOut + "/calls cannot be written");
    NullFunctions__Report();
    printf("finished at retrace %lld\n", gRetraces);
    _exit(0);       // the game never destroys its global objects
}
void OnRetrace()
{
    ScriptLog__Retrace();
    if (gGame) gGame->idleTime = 0;         // the title starts no movies by itself (rule 9 of reference/README.md)
    if (gRetraces == sWarp) {
        int level = CGameMgr__FindLevel(gGame, sLevel.c_str());
        SaveGame__CancelRestore(gGame->saveGame, level);
        CWorld__StartVolumeFade(gWorld, 1, 0.75f);
        ScriptLog__Event("goto", sLevel.c_str());
        gScriptLogQuiet = true;
        CWorld__ChangeLevel(gWorld, level, 0);
        gScriptLogQuiet = false;
    }
    if (gRetraces >= sLast) End();
}
void RunLevel()
{
    if (FindEvent("open", sLevel) < 0) Fail("the reference opens no level on the tape " + sTape);
    ReadSymbols();
    gSkipTitle = 1;
    char* arguments[] = { (char*)"script_run", 0 };
    EngineBase__InitializeSystem(gEngine, 1, arguments);
    if (!gEngine->Init("")) Fail("the engine did not start");
    gLevelRequest.level = CGameMgr__FindLevel(gGame, sLevel.c_str());
    if (gLevelRequest.level < 0) Fail("the game has no level " + sLevel);
    gGame->setup.state = SETUP_LEVEL;
    gGame->state = 0;           // SetMode deletes the title, which Init had started
    gScriptLogEvent = OnEvent;
    gGame->SetMode(CGameMgr::kLevel);
    for (;;) gEngine->RunFrame();
}
}

void ScriptLog__OldMemory(CActor* enemy, S32& phase)
{
    if (phase == 0 && gGame && gGame->setup.level == CGameMgr__FindLevel(gGame, sLevel.c_str()))
        for (auto& e : kNotBegun) if (sTape == e.tape && enemy->serial == e.serial) phase = -1;
}

int main(int argc, char** argv)
{
    UnitOrder__Check();
    if (argc < 5) Fail("usage: script_run IMAGE REFERENCE TAPE OUT [--level] [--last RETRACE] [--count RETRACE] [--sound] [--music] [--as-reference]");
    setvbuf(stdout, 0, _IONBF, 0);
    sReference = argv[2];
    sTape = argv[3];
    sOut = argv[4];
    bool level = false, sound = false;
    for (int i = 5; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--level") level = true;
        else if (a == "--sound") sound = true;
        else if (a == "--music") sound = gMusicAlone = true;
        else if (a == "--as-reference") gSoundAsReference = true;
        else if (a == "--last" && i + 1 < argc) sLast = atoi(argv[++i]);
        else if (a == "--count" && i + 1 < argc) gCountedRetrace = atoi(argv[++i]);
        else Fail("unknown option " + a);
    }
    std::string error = sPads.Load((sReference + "/tapes/" + sTape + ".t2rec").c_str());
    if (!error.empty()) Fail(error);
    if (!sLast && !sPads.records.empty()) sLast = sPads.records.back().retrace;
    Pad__Play(&sPads);
    Disc__Open(argv[1]);
    ScriptLog__Start(sOut);
    FILE* files = fopen((sOut + "/files.tsv").c_str(), "w");
    if (!files) Fail(sOut + "/files.tsv cannot be written");
    fputs(DISC_LOG_HEAD "\n", files);
    DiscLog__Open(files);
    if (sound && !SoundFile__Open((sOut + "/sound.wav").c_str())) Fail(sOut + "/sound.wav cannot be written");
    Retrace__On(kRetraceTest, OnRetrace);
    if (level) {
        Threads__Run(RunLevel);
    } else {
        sWarp = FindEvent("goto", sLevel);
        Threads__Run([] { char* game[] = { (char*)"script_run", 0 }; Game__Main(1, game); });
    }
    Fail("the game has ended before the tape");
}
