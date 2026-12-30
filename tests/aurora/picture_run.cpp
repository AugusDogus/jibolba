// Runs the game from its own main with an input tape, like tape_run, with Aurora behind its GX calls and without a window, and writes pictures.
//   picture_run IMAGE TAPE LAST_RETRACE OUT [options]       OUT/state.tsv: a line for each retrace, OUT/f01234.ppm: pictures
//   --shots R,R-R,...       R: the first picture that the game ends at or after this retrace, f and this number. R-R: all pictures that it ends in this
//                           time, f and the retrace in which each ends. The console shows a picture 2 or more retraces after its end
//   --from RETRACE          draws nothing before it, for pictures far into a long tape. What the game draws only once and keeps can then be missing
//   --level LEVEL           starts in this level instead of with the title
//   --goto LEVEL RETRACE    changes to a level at this retrace, as the reference does
//   --60                    with the pictures in between (sdk/gx_between.h): of a wanted picture also f01234b.ppm, the one before it
//   --quads R-R             with --60: writes OUT/quads.tsv, where the quads on the screen lie in the pictures from the first retrace to the second and in the ones before
//                           them (tests/shell/between.py)
//   --size WIDTH HEIGHT     of the pictures, default 640 480
//   --aspect 16:9            of what the game draws, default 4:3
//   --cache FOLDER          for compiled pipelines; must exist
//   --movies HOW            decoded, blank or skipped (tests/movies/show_movies.h); without it there are none
//   --card FILE             this memory card is in the slot (sdk/card.h)
//   --no-disc R-R           the disc image cannot be read from the first retrace up to the second (tests/disc/removable_image.h)
//   --keys                  the hints are those for a player with keyboard and mouse. place_run does not have it
//   --host-words            the messages about saved games and the disc image as the player's program has them (port/host_words.h)
//   --measure R-R           prints what a picture costs from the first retrace to the second (measure.h, speed.sh)
//   --look WORDS            the picture with the Look (gx_main.h), like full, or original,light,bloom=0.4: full or original, then what is different. Without it the console's
//                           picture at the size of --size. remaster light highlights anisotropy occlusion=N bloom=N sharpening=N natural=N vivid=N warm=N resolution=N msaa=N
//   --change-look RETRACE WORDS     another Look from this retrace on (msaa stays)
// place_run is the same with the logged units of the game (tests/scripts), for comparisons with the reference (places.py): state.tsv has all random numbers, and
//   --old-memory N,N=P,...  what the console's memory held for these enemies after the warp (tests/scripts/old_memory.py)
#include "game/functions.h"
#include "game/actor.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/world.h"
#include "port/host_words.h"
#include "probe/unit_order.h"
#include "sdk/card.h"
#include "sdk/dvd.h"
#include "sdk/gx_between.h"
#include "sdk/gx_main.h"
#include "sdk/null_functions.h"
#include "sdk/os_thread.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include "tests/aurora/measure.h"
#include "tests/disc/removable_image.h"
#include "tests/movies/show_movies.h"
#ifdef WITH_SCRIPT_LOG
#include "tests/scripts/old_memory.h"
#include "tests/scripts/script_log.h"
#else
#include "shell/input.h"
#include "tests/tape/state_line.h"
#endif
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <time.h>
#include <unistd.h>
#include <vector>

extern "C" int Game__Main(int argc, char** argv);
extern "C" S32 gSkipTitle;
extern "C" void Gfx__SetPictureShape(float aspect);

extern "C" void GXFlush();
namespace aurora::gx::fifo { void clear_buffer(); }

namespace {
const char* sStart;
const char* sLevel;
int sWarp = -1, sLast, sFrom;
std::string sOut;
struct Shots { int first, last; bool all; };
std::vector<Shots> sShots;
InputTape sTape;
int sPictures, sBetween;
Measure sMeasure;
bool sSixty;
Shots sWatched = { -1, -1, true };
FILE* sQuads;
int sChangeLook = -1;
gx_main::Look sOtherLook;

[[noreturn]] void Fail(const std::string& why) { fprintf(stderr, "picture_run: %s\n", why.c_str()); _exit(2); }

#ifdef WITH_SCRIPT_LOG
void StartState() { ScriptLog__Start(sOut); }
void WriteState() { ScriptLog__Retrace(); }
void WriteWarp(bool begins) { if (begins) ScriptLog__Event("goto", sLevel); gScriptLogQuiet = begins; }     // one event, not the one of the call
void EndState() { ScriptLog__Stop(); }
#else
FILE* sState;
void StartState()
{
    sState = fopen((sOut + "/state.tsv").c_str(), "w");
    if (!sState) Fail(sOut + "/state.tsv cannot be written. The folder has to be there.");
    fputs(STATE_LINE_HEAD "\n", sState);
}
void WriteState() { StateLine__Write(sState); }
void WriteWarp(bool) {}
void EndState() { if (fclose(sState)) Fail("state.tsv could not be written to its end"); }
#endif

double Seconds(clockid_t clock) { timespec t; clock_gettime(clock, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

int FindLevel(const char* name)
{
    int level = CGameMgr__FindLevel(gGame, name);
    if (level < 0) Fail(std::string("the game has no level ") + name);
    return level;
}

void Write(const gx_main::Picture& picture, int retrace, const char* which = "")
{
    char name[32];
    snprintf(name, sizeof(name), "/f%05d%s.ppm", retrace, which);
    FILE* out = fopen((sOut + name).c_str(), "wb");
    if (!out) Fail(sOut + name + " cannot be written. The folder has to be there.");
    fprintf(out, "P6\n%u %u\n255\n", picture.width, picture.height);
    for (size_t i = 0; i < picture.rgba.size(); i += 4) fwrite(&picture.rgba[i], 1, 3, out);
    fclose(out);
}

void AddShots(const char* text)
{
    for (char* p = (char*)text; *p; ) {
        Shots s;
        s.first = s.last = strtol(p, &p, 10);
        s.all = *p == '-';
        if (s.all) s.last = strtol(p + 1, &p, 10);
        sShots.push_back(s);
        if (*p == ',') p++;
        else if (*p) Fail("--shots wants numbers, or two with a - between them");
    }
}

void WriteQuads()
{
    if (!sQuads || gRetraces < sWatched.first || gRetraces > sWatched.last) return;
    for (const gx_between::Watched& q : gx_between::ScreenQuads()) {
        fprintf(sQuads, "%lld\t%d\t%p", gRetraces, q.id, q.window);
        for (const float* corners : { q.real, q.between }) for (int i = 0; i < 4; i++) fprintf(sQuads, "\t%.6f\t%.6f", corners[i * 3], corners[i * 3 + 1]);
        fputs("\n", sQuads);
    }
}

// The number of the file for the picture that ends now, -1 for none.
int Wanted()
{
    for (size_t i = 0; i < sShots.size(); i++) {
        Shots s = sShots[i];
        if (gRetraces < s.first || (s.all && gRetraces > s.last)) continue;
        if (s.all) return (int)gRetraces;
        sShots.erase(sShots.begin() + i);
        return s.first;
    }
    return -1;
}

void DropCommands() { GXFlush(); aurora::gx::fifo::clear_buffer(); }
// Without an open picture Aurora only collects the commands (src/sdk/gx_between.cpp).
bool Skips()
{
    static bool open = true;
    if (gRetraces < sFrom) {
        if (open) gx_main::EndPicture();
        else DropCommands();
        open = false;
        return true;
    }
    if (!open && !gx_main::BeginPicture()) Fail("a picture was not begun");
    if (!open) DropCommands();
    bool begins = !open;
    open = true;
    return begins;
}

void OnEndPicture()
{
    if (sFrom && Skips()) return;
    sMeasure.Picture(gRetraces);
    int number = Wanted();
    static bool keeps;                      // not yet in the first picture
    if (keeps) {
        bool between = gx_between::End();
        if (between) {
            WriteQuads();
            sBetween++;
            if (!gx_main::BeginPicture()) Fail("a picture was not begun");
            gx_between::SendBetween();
            if (number >= 0) {
                gx_main::Picture picture;
                if (!gx_main::EndPictureAndRead(&picture)) Fail("a picture could not be read");
                Write(picture, number, "b");
            } else gx_main::EndPicture();
        }
        if (!gx_main::BeginPicture()) Fail("a picture was not begun");
        gx_between::SendReal();
    }
    if (number >= 0) {
        gx_main::Picture picture;
        if (!gx_main::EndPictureAndRead(&picture)) Fail("a picture could not be read");
        Write(picture, number);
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
    keeps = sSixty;
    if (keeps) gx_between::Begin();
    else if (!gx_main::BeginPicture()) Fail("a picture was not begun");
}

void ReadLook(const std::string& words, gx_main::Look& l, unsigned& msaa)
{
    for (size_t at = 0; at < words.size(); ) {
        size_t end = std::min(words.find(',', at), words.size()), equals = std::min(words.find('=', at), end);
        std::string word = words.substr(at, equals - at);
        float value = equals < end ? atof(words.c_str() + equals + 1) : 1;
        at = end + 1;
        if (word == "full") { l = gx_main::Look(); msaa = 4; }
        else if (word == "original") { l = gx_main::OriginalLook(); l.resolution = 0; msaa = 1; }
        else if (word == "light") l.light_by_pixel = value;
        else if (word == "remaster") l.remaster = value;
        else if (word == "highlights") l.highlights = value;
        else if (word == "anisotropy") l.anisotropy = equals < end ? value : 16;
        else if (word == "occlusion") l.occlusion = value;
        else if (word == "bloom") l.bloom = value;
        else if (word == "sharpening") l.sharpening = value;
        else if (word == "natural" || word == "vivid" || word == "warm") {
            l.colour = word == "natural" ? gx_main::Look::kNatural : word == "vivid" ? gx_main::Look::kVivid : gx_main::Look::kWarm;
            l.colour_strength = value;
        }
        else if (word == "resolution") l.resolution = value;
        else if (word == "msaa") msaa = value;
        else Fail("--look does not know " + word);
    }
}

void OnRetrace()
{
    if (gRetraces == sChangeLook) gx_main::SetLook(sOtherLook);
    WriteState();
    ShowMovies__Write(sOut);
    if (gGame && !gShowMovies) gGame->idleTime = 0;         // the title screen starts no movies by itself
    if (gGame && !gWorld && sStart) gGame->setup.state = SETUP_LEVEL;
    if (gRetraces == sWarp) {
        if (!gWorld) Fail("there is no world yet at the retrace of --goto");
        int level = FindLevel(sLevel);
        SaveGame__CancelRestore(gGame->saveGame, level);
        CWorld__StartVolumeFade(gWorld, 1, 0.75f);
        WriteWarp(true);
        CWorld__ChangeLevel(gWorld, level, 0);
        WriteWarp(false);
    }
    if (gRetraces == sLast) {
        NullFunctions__Report();
        sMeasure.Report();
        gx_main::Counters n = gx_main::LastPicture();
        printf("shaders that light by the pixel %d, that could not be made so %d\n", n.pixel_shaders, n.unknown_shaders);
        printf("finished after %d pictures, %d in between\n", sPictures, sBetween);
        fflush(stdout);
        if (sQuads && fclose(sQuads)) Fail("quads.tsv could not be written to its end");
        EndState();
        _exit(0);
    }
}
}

int main(int argc, char** argv)
{
    UnitOrder__Check();
    setvbuf(stdout, 0, _IOLBF, 0);
    if (argc < 5) Fail("usage: picture_run IMAGE TAPE LAST_RETRACE OUT [--shots R,R-R] [--level LEVEL] [--goto LEVEL RETRACE] [--size WIDTH HEIGHT] [--aspect A:B] [--cache FOLDER] [--card FILE]");
    sLast = atoi(argv[3]);
    sOut = argv[4];
    gx_main::Settings settings;
    const char *card = 0, *oldMemory = "";
    settings.headless = true;
    settings.pipelines = gx_main::Settings::kWait;
    ReadLook("original", settings.look, settings.msaa);
    for (int i = 5; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&] { if (++i == argc) Fail("a value is missing behind " + a); return argv[i]; };
        if (a == "--level") sStart = next();
        else if (a == "--goto") { sLevel = next(); sWarp = atoi(next()); }
        else if (a == "--size") { settings.width = atoi(next()); settings.height = atoi(next()); }
        else if (a == "--60") sSixty = true;
        else if (a == "--quads") { if (sscanf(next(), "%d-%d", &sWatched.first, &sWatched.last) != 2) Fail("--quads wants two retraces with a - between them"); }
        else if (a == "--aspect") {
            float across, down;
            if (sscanf(next(), "%f:%f", &across, &down) != 2 || !(across > 0) || !(down > 0)) Fail("--aspect wants two numbers, as in 16:9");
            Gfx__SetPictureShape(across / down);
        }
        else if (a == "--cache") settings.folder = next();
        else if (a == "--movies") { std::string how = next(); if (!ShowMovies__Set(how)) Fail("--movies wants decoded, blank or skipped, not " + how); }
        else if (a == "--card") card = next();
        else if (a == "--no-disc") { if (!RemovableImage__Set(next())) Fail("--no-disc wants two retraces with a - between them"); }
        else if (a == "--host-words") gHostWords = true;
#ifndef WITH_SCRIPT_LOG
        else if (a == "--keys") input::Connect();       // the tape plays all the same
#endif
        else if (a == "--shots") AddShots(next());
        else if (a == "--from") sFrom = atoi(next());
        else if (a == "--measure") { if (!sMeasure.Set(next())) Fail("--measure wants two retraces with a - between them"); }
        else if (a == "--look") ReadLook(next(), settings.look, settings.msaa);
        else if (a == "--change-look") { sChangeLook = atoi(next()); unsigned msaa; sOtherLook = settings.look; ReadLook(next(), sOtherLook, msaa); }
#ifdef WITH_SCRIPT_LOG
        else if (a == "--old-memory") oldMemory = next();
#endif
        else Fail("unknown option " + a);
    }
    std::string error = sTape.Load(argv[2]);
    if (!error.empty()) Fail(error);
#ifdef WITH_SCRIPT_LOG
    if (!(error = OldMemory__Set(oldMemory, sWarp)).empty()) Fail(error);
#endif
    if (sWatched.first >= 0) {
        if (!sSixty) Fail("--quads needs --60");
        gx_between::Watch();
        if (!(sQuads = fopen((sOut + "/quads.tsv").c_str(), "w"))) Fail(sOut + "/quads.tsv cannot be written. The folder has to be there.");
    }
    Pad__Play(&sTape);
    StartState();
    Disc__Open(argv[1]);
    if (!gShowMovies) Disc__HideMovies();
    if (card && !(error = Card__Insert(card)).empty()) Fail(error);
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
