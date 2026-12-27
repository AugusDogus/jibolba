// Plays a tape of the reference in the native port and compares the memory of the game with the reference's images on the way.
//   state_run IMAGE REFERENCE TAPE TABLE OUT [options] MOMENT...
// REFERENCE is the folder of the reference ($REF of reference/README.md). TABLE is made by layouts.py for this program. MOMENT is the name of an image of
// the tape: loaded_LEVEL, archive_LEVEL, update_LEVEL (the last time on the tape) or fRETRACE. OUT gets MOMENT.tsv with every difference, and the script log.
//   --known FILE     instead of tests/state/known_differences.txt
//   --unset          only writes OUT/MOMENT.unset: the places that nobody has written since they were allocated. The next run does not compare them
// Exit code 0: every difference has a name. 1: some have none. 2: could not run.
#include "game/functions.h"
#include "game/actor.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/world.h"
#include "data/heap.h"
#include "probe/unit_order.h"
#include "sdk/dvd.h"
#include "sdk/os_thread.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include "tests/scripts/script_log.h"
#include "tests/scripts/silent_voices.h"
#include "state_compare.h"
#include <map>
#include <set>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

extern "C" int Game__Main(int argc, char** argv);

namespace {
std::string sRun, sOut, sKnown = "tests/state/known_differences.txt", sTape, sWarpLevel;
std::map<std::string, long long> sMoments;      // still to come, with their retrace in the reference
long long sWarp = -1;
int sResult;
bool sUnset;
StateTable sTable;
InputTape sPads;

[[noreturn]] void Fail(const std::string& why) { fprintf(stderr, "state_run: %s\n", why.c_str()); _exit(2); }

// Calls line(retrace, second, third) for each line of a table of the reference.
template <class F> void Read(const std::string& name, F line)
{
    std::string path = sRun + "/" + name;
    FILE* f = fopen(path.c_str(), "r");
    if (!f) Fail(path + " cannot be read. Make the reference with reference/build.sh and reference/run.sh, or give its folder.");
    char text[400], second[200], third[200];
    int retrace;
    while (fgets(text, sizeof text, f)) if (sscanf(text, "%d\t%199[^\t]\t%199[^\t\n]", &retrace, second, third) == 3) line(retrace, second, third);
    fclose(f);
}

void Compare(const std::string& moment)
{
    auto m = sMoments.find(moment);
    if (m == sMoments.end() || gRetraces < sWarp) return;       // before the warp the tape may pass through the same level
    printf("%s: retrace %lld, in the reference %lld\n", moment.c_str(), gRetraces, m->second);
    int fresh = StateCompare__Run(sTable, (sRun + "/dumps/" + moment + ".mem").c_str(), sKnown.c_str(), sTape.c_str(), moment.c_str(), (sOut + "/" + moment + ".tsv").c_str(),
        (sOut + "/" + moment + ".unset").c_str(), sUnset);
    if (fresh < 0) _exit(2);
    if (fresh) sResult = 1;
    sMoments.erase(m);
    if (sMoments.empty()) { ScriptLog__Stop(); _exit(sResult); }
}

// Enemies whose first state the old memory of the console decides. CEnemy::Setup reads state and statePhase before anything has set them; the port gives
// them 0. Where the memory held something else in statePhase, the enemy does not begin while the level loads. One can tell it from the image: the state is
// still the first one, and prevStatePhase has the old value.
std::set<int> sNotBegun;
void ReadNotBegun(const std::string& path)
{
    int type = 0;
    U32 vtable = 0;
    for (auto& c : sTable.classThere) if (sTable.types[c.second].name == "CEnemy") { vtable = c.first; type = c.second; }
    FILE* f = fopen(path.c_str(), "rb");
    if (!f || !type) { if (f) fclose(f); return; }
    std::vector<U8> memory(0x3800000);
    size_t size = fread(memory.data(), 1, memory.size(), f);
    fclose(f);
    auto place = [&](const char* name) { return sTable.Place(type, name); };
    auto word = [&](size_t at) { return at + 4 <= size ? memory[at] << 24 | memory[at + 1] << 16 | memory[at + 2] << 8 | memory[at + 3] : 0; };
    const int serial = place("serial"), state = place("state"), phase = place("statePhase"), before = place("prevStatePhase"), pointer = sTable.types[type].vtableThere;
    for (size_t at = 0; at + 4 <= size; at += 4)
        if ((U32)word(at) == vtable && at >= (size_t)pointer && !word(at - pointer + state) && !word(at - pointer + phase) && word(at - pointer + before)) sNotBegun.insert(word(at - pointer + serial));
}

void OnRetrace()        // the same steps in the same order as in the reference (reference/README.md)
{
    ScriptLog__Retrace();
    Compare("f" + std::to_string(gRetraces));
    if (gGame) gGame->idleTime = 0;
    if (gRetraces == sWarp) {
        int level = CGameMgr__FindLevel(gGame, sWarpLevel.c_str());
        if (level < 0 || !gWorld) Fail("the warp is not possible: no world, or no level " + sWarpLevel);
        SaveGame__CancelRestore(gGame->saveGame, level);
        CWorld__StartVolumeFade(gWorld, 1, 0.75f);
        CWorld__ChangeLevel(gWorld, level, 0);
    }
    if (gRetraces >= sPads.records.back().retrace) Fail("the tape ends before " + sMoments.begin()->first);
}
}

void ScriptLog__OldMemory(CActor* enemy, S32& phase)
{
    if (phase == 0 && gRetraces >= sWarp && sNotBegun.count(enemy->serial)) phase = -1;
}

int main(int argc, char** argv)
{
    UnitOrder__Check();
    std::vector<std::string> places;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&] { if (++i >= argc) Fail("a value is missing behind " + a); return argv[i]; };
        if (a == "--known") sKnown = next();
        else if (a == "--unset") { sUnset = true; gHeapFill = 205; }
        else if (a[0] == '-') Fail("unknown option " + a);
        else places.push_back(a);
    }
    if (places.size() < 6) Fail("usage: state_run IMAGE REFERENCE TAPE TABLE OUT [--known FILE] [--unset] MOMENT...");
    setvbuf(stdout, 0, _IOLBF, 0);
    sTape = places[2];
    sRun = places[1] + "/runs/" + sTape;
    sOut = places[4];
    std::map<std::string, long long> images;
    Read("dumps.tsv", [&](int retrace, const char* name, const char*) { images[name] = retrace; });
    for (size_t i = 5; i < places.size(); i++) {
        if (!images.count(places[i])) Fail("the reference has no image " + places[i] + " of the tape " + sTape);
        sMoments[places[i]] = images[places[i]];
    }
    Read("events.tsv", [&](int retrace, const char* event, const char* level) { if (!strcmp(event, "goto")) { sWarp = retrace; sWarpLevel = level; } });
    std::string error = sPads.Load((places[1] + "/tapes/" + sTape + ".t2rec").c_str());
    if (!error.empty() || sPads.records.empty()) Fail(error.empty() ? "the tape is empty" : error);
    if (!sTable.Read(places[3].c_str())) _exit(2);
    if (!sWarpLevel.empty()) ReadNotBegun(sRun + "/dumps/loaded_" + sWarpLevel + ".mem");
    if (!sNotBegun.empty()) {
        std::string serials;
        for (int serial : sNotBegun) serials += " " + std::to_string(serial);
        printf("%zu enemies do not begin at once, because the console's memory held something else in their state:%s\n", sNotBegun.size(), serials.c_str());
    }
    Pad__Play(&sPads);
    Disc__Open(places[0].c_str());
    StateCompare__Watch();
    ScriptLog__Start(sOut);
    gScriptLogEvent = [](const std::string& what, const std::string& argument) { Compare(what + "_" + argument); };
    Retrace__On(kRetraceTest, OnRetrace);
    SilentVoices__Start();
    Threads__Run([] {
        static char name[] = "tak2";
        char* arguments[] = { name, 0 };
        Game__Main(1, arguments);
    });
    Fail("the game has left its main or asked for a reset, before the last comparison");
}
