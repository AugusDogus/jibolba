// Plays a route through the game: a list of goals, and the input that reached them the last time. Where the input is missing or does not reach
// its goal any more, the program searches for another way (search.h).
//   route_run IMAGE ROUTE... [options]        several routes are played one after the other, only the last one is changed
// Options:
//   --save            writes what was found into ROUTE
//   --tape FILE       all of the input as a tape for tape_run and the reference (sdk/input_tape.h)
//   --state FILE      a line of state for each retrace, as tape_run writes it; only with --play
//   --card FILE       this memory card is in the slot; it must be there
//   --level LEVEL     starts in this level instead of with the title
//   --play            searches nothing: a goal that is not reached ends the run with 1
//   --say N           prints where the player is every N retraces
//   --scripts NAMES   prints each native function that a script calls; NAMES has lines "HASH NAME" (read_scripts.py --names)
//   --crashes DIR     keeps the input of tries that ended the program
//   --jobs N          processes of a search (6)
//   --live FIFO       at the end of the last route: waits for more lines from this pipe, for someone who looks for the way. A line that does not reach its goal
//                     leaves no trace, "undo" takes back the last one, "quit" ends; "look", "near R", "actor NAME", "vars NAME", "data", "trace on|off|TEXT", "tape FILE",
//                     "file ROUTE" (goes on in a new file) only show or write something
// A line of ROUTE is empty, a comment (#), the input that the line above it had the last time (=, see keys.h) or one of
//   wait N                        nothing is pressed for N retraces
//   press BUTTONS [N]             held for N retraces (4), then released for as many
//   until GOAL [press BUTTONS] [most N]     waits for a goal (goal.h), and presses the buttons every 40 retraces
//   walk X Z [within R] [most N] [with BUTTONS] [run] [anyhow]    straight there; run: with L held, the juju run
//   meet ACTOR [the same]         straight to an actor, also if it moves
//   go X Y Z [within R] [height H] [seed N] [ahead D] [most N] [run] [dry]     along the way of the map (nav.h), with jumps
//   flea ACTOR [up U] [sleep]     sends the flea to bite an actor, or to put it to sleep
//   take ACTOR [within R]         goes to the nearest one and presses X: lifts it, gets onto it
//   vary N LINE [/ LINE...]       plays these lines N times from here, with another number for each ?A:B in them, and keeps the first time that all went well
//   find GOAL [OPTION VALUE...]   searches: toward "X Y Z" or @ACTOR, seconds, grid, moves, short, long, up, most, seed, health, stay 1, falls 1, margin, partial, beat NAME or all, survive 1, never GOAL
//   fight [only NAME] [within R] [until GOAL] [most N]     goes to the nearest enemy and hits it, until none is left within R (12) or the goal is reached.
//        keep D opening ANIMATION flee ANIMATION     stays at this distance until it plays an animation in which it can be hurt, and runs from others;
//        attack KEYS reach R: presses these beside the enemy, with commas in place of blanks: 4:B,6,4:X,50 is the lightning. With a stick in them he goes on
//        charge N: holds B for N retraces before it lets go, against shields;     run: holds L on the way, for what is faster than he;     aside 1 or -1: runs to the side; jump N: jumps N retraces after that begins
//   expect GOAL                   has to be true now
//   keys                          only the input below it
//   play KEYS                     this input (keys.h)
//   list DIR                      writes the level's actors and scripts (level_list.h)
//   stop                          leaves out the rest
#include "driver.h"
#include "goal.h"
#include "keys.h"
#include "level_list.h"
#include "nav.h"
#include "player.h"
#include "search.h"
#include "game/functions.h"
#include "game/actor.h"
#include "game/actor_mgr.h"
#include "game/fighter.h"
#include "game/avatar.h"
#include "game/cutscene.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/script.h"
#include "game/world.h"
#include "probe/unit_order.h"
#include "sdk/card.h"
#include "sdk/dvd.h"
#include "sdk/os_thread.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include "tests/movies/show_movies.h"
#include "tests/tape/state_line.h"
#include <algorithm>
#include <atomic>
#include <errno.h>
#include <fcntl.h>
#include <map>
#include <math.h>
#include <signal.h>
#include <sstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

extern "C" int Game__Main(int argc, char** argv);
extern "C" S32 gSkipTitle;
extern void (*gScriptTrace)(ts_Actor* ts, int thread, int import);

namespace {
void Trace(ts_Actor* ts, int thread, int import);
struct Line { std::string text; std::vector<Keys> keys; };
std::vector<Line> sLines;
FILE* sState;
const char *sImage, *sTape, *sStart, *sLive;
std::vector<std::string> sRoutes;
std::string sRoute;             // the one that is played now
bool sSave, sOnlyPlay, sPlayOnly;
std::string sTrace;             // only calls with this text in them
int sSay, sJobs = 6;
std::string sCrashes;

[[noreturn]] void Fail(const std::string& why) { fflush(stdout); fprintf(stderr, "route_run: %s\n", why.c_str()); _exit(2); }

void ReadRoute()
{
    sLines.clear();
    FILE* f = fopen(sRoute.c_str(), "r");
    if (!f) Fail(sRoute + " cannot be read");
    std::string text;
    for (int c; (c = fgetc(f)) != EOF;) text += (char)c;
    fclose(f);
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line[0] == '=') {
            if (sLines.empty() || !Keys__Parse(line.substr(1), sLines.back().keys)) Fail("this is no input: " + line.substr(0, 80));
        } else sLines.push_back({ line, {} });
    }
}
void WriteRoute()
{
    std::string path = sRoute + ".new";
    FILE* f = fopen(path.c_str(), "w");
    if (!f) Fail(path + " cannot be written");
    for (const Line& l : sLines) {
        fprintf(f, "%s\n", l.text.c_str());
        std::istringstream in(Keys__Text(l.keys));
        for (std::string line; std::getline(in, line);) fprintf(f, "= %s\n", line.c_str());
    }
    if (fclose(f) || rename(path.c_str(), sRoute.c_str())) Fail(sRoute + " cannot be written");
}
void WriteTape(const std::string& path)
{
    InputTape tape;
    U32 at = 0;
    PadState pads[InputTape::kPorts];
    for (const Keys& k : gGiven) for (int i = 0; i < k.count; i++) { Keys__ToPad(k, pads); tape.Add(at++, pads); }
    std::string error = tape.Save(path.c_str());
    if (!error.empty()) Fail(error);
}
[[noreturn]] void End(int code)
{
    if (sSave) WriteRoute();
    if (sTape) WriteTape(sTape);
    printf("%s after %lld retraces, %s\n", code ? "STOPPED" : "finished", gRetraces, Player__Text(Player__Look()).c_str());
    fflush(0);
    _exit(code);
}

void Say()
{
    static int level = -2;
    static std::string scene;
    static bool running;
    PlayerView v = Player__Look();
    CutscenePlayer* scenes = gGame ? (CutscenePlayer*)gGame->cutscenePlayer : 0;
    if (v.level != level) printf("%lld: level %s\n", gRetraces, Player__LevelName(v.level));
    level = v.level;
    bool now = scenes && (scenes->flags & CUTSCENE_RUNNING);
    if (now != running && scenes) printf("%lld: scene %s %s\n", gRetraces, (const char*)scenes->name, now ? "begins" : "ends");
    running = now;
    if (sSay && gRetraces % sSay == 0) printf("%lld: %s\n", gRetraces, Player__Text(v).c_str());
}
void Give(const Keys& k) { Driver__Give(k); Say(); }
void Give(U16 buttons, int x, int y) { Give({ 1, buttons, (S8)x, (S8)y }); }
void PlayKeys(const std::vector<Keys>& keys)
{
    for (const Keys& k : keys) for (int i = 0; i < k.count;) { long long before = gRetraces; Give({ 1, k.buttons, k.x, k.y }); i += (int)(gRetraces - before); }
}

struct Words {
    std::vector<std::string> w;
    size_t i = 0;
    const std::string& line;
    explicit Words(const std::string& l) : line(l) { std::istringstream in(l); for (std::string s; in >> s;) { if (s[0] == '#') break; w.push_back(s); } }
    bool More() const { return i < w.size(); }
    std::string Next() { if (!More()) Fail("a word is missing at the end of: " + line); return w[i++]; }
    float Number() { std::string s = Next(); char* end; float f = strtof(s.c_str(), &end); if (*end) Fail(s + " is no number in: " + line); return f; }
    Goal ReadGoal() { Goal g; if (!Goal__Parse(w, i, g)) Fail("no goal, or an actor or level that is not there, in: " + line); return g; }
};

bool Until(Words& w)
{
    Goal goal = w.ReadGoal();
    U16 buttons = 0;
    int most = 6000;
    while (w.More()) {
        std::string s = w.Next();
        if (s == "press") { if (!Keys__Buttons(w.Next(), buttons)) Fail("no buttons in: " + w.line); }
        else if (s == "most") most = (int)w.Number();
        else Fail(s + " is unknown in: " + w.line);
    }
    for (int i = 0; i < most; i++) {
        if (Goal__Reached(goal, Player__Look())) return true;
        Give(i % 40 >= 20 && i % 40 < 24 ? buttons : 0, 0, 0);
    }
    return false;
}
// Straight to a place, or to an actor that may move.
bool Walk(Words& w, bool toActor)
{
    std::string name;
    float x = 0.0f, z = 0.0f, within = toActor ? 1.5f : 1.0f;
    if (toActor) name = w.Next();
    else { x = w.Number(); z = w.Number(); }
    int most = 1200;
    bool anyhow = false;        // good, too, if something holds him up on the way
    U16 buttons = 0, hold = 0;
    while (w.More()) {
        std::string s = w.Next();
        if (s == "within") within = w.Number();
        else if (s == "most") most = (int)w.Number();
        else if (s == "run") hold = 0x40;
        else if (s == "anyhow") anyhow = true;
        else if (s == "with") { if (!Keys__Buttons(w.Next(), buttons)) Fail("no buttons in: " + w.line); }
        else Fail(s + " is unknown in: " + w.line);
    }
    S8 sx = 0, sy = 0;
    for (int i = 0; i < most; i++) {
        PlayerView v = Player__Look();
        if (!v.there) return false;
        if (toActor) {
            CActor* a = Player__FindActor(name.c_str());
            if (!a) return false;
            x = a->pos.x;
            z = a->pos.z;
        }
        float dx = x - v.pos.x, dz = z - v.pos.z, away = hypotf(dx, dz);
        if (away <= within) return true;
        if (i % 4 == 0) Player__Stick(dx, dz, away < 1.5f ? 0.6f : 1.0f, &sx, &sy);
        Give((i % 14 < 4 ? buttons : 0) | hold, sx, sy);
    }
    return anyhow;
}
// Aims the flea at an actor, throws it, steers it there and lets it bite.
bool Flea(Words& w)
{
    enum { kAim = 0, kFly = 5, kOnTarget = 7 };         // FleaStep (avatar/flea_state_2.cpp)
    std::string name = w.Next();
    float up = 0.0f, lead = 1.0f;
    bool sleep = false;
    while (w.More()) {
        std::string s = w.Next();
        if (s == "up") up = w.Number();
        else if (s == "lead") lead = w.Number();        // how much it goes ahead of a target that moves, 1: as if that goes on straight
        else if (s == "sleep") sleep = true;            // does not bite, but puts it to sleep
        else Fail(s + " is unknown in: " + w.line);
    }
    for (int i = 0; i < 20; i++) Give(0, 0, 0);
    AvatarModeRoam& roam = gWorld->players[0]->roamMode;
    AvatarRoamFlea& flea = roam.flea;
    auto on = [&] { return AvatarModeRoam__GetStateId(&roam) == AVATAR_ROAM_FLEA; };
    for (int i = 0; i < 200 && !on(); i++) Give(i % 40 < 4 ? 0x10 : 0, 0, 0);
    if (!on()) return false;
    bool bitten = false;
    int steady = 0;
    std::vector<Vec3f> places;          // of the target in each retrace, for where it will be
    for (int i = 0; i < 1500 && on(); i++) {
        CActor* a = Player__FindActor(name.c_str());
        if (!a) { if (!bitten) return false; Give(0, 0, 0); continue; }
        if (flea.step == kOnTarget) {
            if (flea.target != a) printf("flea: it is on %s\n", flea.target->ts ? flea.target->ts->Name() : "?");
            bitten = flea.target == a;
            Give(i % 10 < 4 ? sleep ? 0x400 : 0x100 : 0, 0, 0);
            continue;
        }
        Vec3f from = flea.step == kAim ? gWorld->cameraMgrs[0].pos : (Vec3f)flea.flea->pos, at = a->pos;
        at.y += up;
        if (IsType(a, kClass_Simple) && !up) at = ((CSimple*)a)->obbCenter;
        places.push_back(a->pos);
        const size_t past = 20;
        if (places.size() > past) {
            Vec3f move = a->pos - places[places.size() - 1 - past];
            float later = (hypotf(at.x - from.x, at.z - from.z) / 5.0f + (flea.step == kAim ? 1.2f : 0.0f)) * 60.0f / past;     // it flies 5 units a second
            if (hypotf(move.x, move.z) * later < 12.0f) at += move * (later * lead);
        }
        float dx = at.x - from.x, dz = at.z - from.z, dy = at.y - from.y, flat = hypotf(dx, dz), rise = dy / (flat > 0.1f ? flat : 0.1f);
        float turn = remainderf(atan2f(dx, dz) - flea.aimYaw, 6.2831853f), tilt = asinf(rise > 0.86f ? 0.86f : rise < -0.86f ? -0.86f : rise) - flea.aimPitch;
        float gain = flea.step == kFly ? 60.0f : 6.0f;
        auto stick = [&](float error) {
            float v = -error * gain, least = flea.step == kFly ? 0.0f : 0.4f;       // the game ignores a stick that is hardly moved
            if (fabsf(error) < 0.015f) return (S8)0;
            if (fabsf(v) < least) v = v < 0 ? -least : least;
            return (S8)lrintf(100.0f * (v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v));
        };
        steady = fabsf(turn) < 0.03f && fabsf(tilt) < 0.03f ? steady + 1 : 0;
        if (sSay && i % sSay == 0) printf("flea: step %d turn %.3f tilt %.3f at %.1f %.1f %.1f, %.1f away\n", flea.step, turn, tilt, from.x, from.y, from.z, flat);
        Give(flea.step == kAim && steady > 6 && i % 10 < 4 ? 0x100 : 0, stick(turn), stick(tilt));
    }
    for (int i = 0; i < 400 && !Player__Look().control; i++) Give(0, 0, 0);
    return bitten;
}
// Goes up to the nearest actor of a name, faces it, and presses X until he is in another state: lifts a barrel or a sheep, gets onto something.
bool Take(Words& w)
{
    std::string name = w.Next();
    float within = 0.85f;
    int most = 600;
    while (w.More()) {
        std::string s = w.Next();
        if (s == "within") within = w.Number();
        else if (s == "most") most = (int)w.Number();
        else Fail(s + " is unknown in: " + w.line);
    }
    const PlayerView start = Player__Look();
    int close = 0;
    for (int i = 0; i < most; i++) {
        PlayerView v = Player__Look();
        if (!v.there) return false;
        if (v.mode != start.mode || v.state != start.state) return true;
        CActor* nearest = 0;
        float best = 1e6f;
        for (ActorListNode* n = gActorMgr->protagonists.head; n; n = n->next) {
            float away = hypotf(n->actor->pos.x - v.pos.x, n->actor->pos.z - v.pos.z);
            if (Player__HasName(n->actor, name.c_str()) && fabsf(n->actor->pos.y - v.pos.y) < 3.0f && away < best) { best = away; nearest = n->actor; }
        }
        if (!nearest) return false;
        float dx = nearest->pos.x - v.pos.x, dz = nearest->pos.z - v.pos.z, off = remainderf(atan2f(dx, dz) - v.yaw, 6.2831853f);
        S8 x, y;
        Player__Stick(dx, dz, best > 1.6f ? 1.0f : 0.5f, &x, &y);
        if (best <= within) close++;
        if (best <= within && fabsf(off) < 0.6f) Give(close % 12 < 4 ? 0x400 : 0, 0, 0);
        else Give(0, x, y);
    }
    return false;
}
bool Go(Words& w)
{
    float x = w.Number(), y = w.Number(), z = w.Number(), within = 1.5f, ahead = 2.0f, height = 2.0f;
    int most = 1200;
    U16 hold = 0;
    float wet = gNavWet;
    unsigned seed = 1;
    while (w.More()) {
        std::string s = w.Next();
        if (s == "within") within = w.Number();
        else if (s == "height") height = w.Number();
        else if (s == "most") most = (int)w.Number();
        else if (s == "seed") seed = (unsigned)w.Number();
        else if (s == "run") hold = 0x40;
        else if (s == "dry") wet = 60.0f;
        else if (s == "ahead") ahead = w.Number();
        else Fail(s + " is unknown in: " + w.line);
    }
    Vec3f to(x, y, z);
    std::swap(gNavWet, wet);
    bool made = Nav__Make(Player__Look().pos, to, within * 0.5f, height, 30.0f);
    std::swap(gNavWet, wet);
    if (!made) return false;
    NavWalker walker(ahead, seed);
    for (int i = 0; i < most; i++) {
        PlayerView v = Player__Look();
        if (!v.there) return false;
        if (v.ground && hypotf(v.pos.x - x, v.pos.z - z) <= within && fabsf(v.pos.y - y) <= height) return true;
        S8 sx, sy;
        bool jump = walker.Step(&sx, &sy);
        if (!v.control) Give(i % 40 < 4 ? 0x100 : 0, 0, 0);
        else Give((jump ? 0x100 : 0) | hold, sx, sy);
    }
    return false;
}
bool Find(Words& w)
{
    Goal goal = w.ReadGoal();
    SearchOptions o;
    o.jobs = sJobs;
    o.crashes = sCrashes;
    while (w.More()) {
        std::string s = w.Next();
        if (s == "toward") {
            o.hasTarget = true;
            if (w.More() && w.w[w.i][0] == '@') {
                CActor* a = Player__FindActor(w.Next().c_str() + 1);
                if (!a) { printf("nobody of that name is here: %s\n", w.line.c_str()); return false; }
                o.target = a->pos;
            } else { o.target.x = w.Number(); o.target.y = w.Number(); o.target.z = w.Number(); }
        }
        else if (s == "seconds") o.seconds = w.Number();
        else if (s == "grid") o.grid = w.Number();
        else if (s == "moves") o.moves = w.Next();
        else if (s == "short") o.shortest = (int)w.Number();
        else if (s == "long") o.longest = (int)w.Number();
        else if (s == "up") o.up = w.Number();
        else if (s == "most") o.most = (int)w.Number();
        else if (s == "seed") o.seed = (unsigned)w.Number();
        else if (s == "health") o.leastHealth = w.Number();
        else if (s == "stay") o.stay = w.Number() != 0;
        else if (s == "beat") { o.beat = w.Next(); if (o.moves == SearchOptions().moves) o.moves = "eeeqcxkaajr"; }
        else if (s == "survive") o.survive = w.Number() != 0;
        else if (s == "partial") o.partial = w.Number();
        else if (s == "margin") o.margin = w.Number();
        else if (s == "falls") o.falls = w.Number() != 0;
        else if (s == "never") o.never.push_back(w.ReadGoal());
        else Fail(s + " is unknown in: " + w.line);
    }
    std::vector<Keys> way;
    if (!Search__Find(goal, o, way)) return false;
    PlayKeys(way);
    if (o.partial <= 0.0f && !Goal__Reached(goal, Player__Look())) { printf("%lld: the way that was found does not reach the goal when it is played again\n", gRetraces); return false; }
    return true;
}

CActor* NearestEnemy(const Vec3f& at, float within, const std::string& name)
{
    CActor* nearest = 0;
    for (ActorListNode* n = gActorMgr->protagonists.head; n; n = n->next) {
        CActor* a = n->actor;
        if (!name.empty() && !Player__HasName(a, name.c_str())) continue;
        if (!IsType(a, name.empty() ? kClass_Fighter : kClass_Simple) || !((CSimple*)a)->envActive || (IsType(a, kClass_Fighter) && ((CFighter*)a)->IsDead())) continue;
        float away = hypotf(a->pos.x - at.x, a->pos.z - at.z);
        if (away < within && fabsf(a->pos.y - at.y) < 8.0f) { within = away; nearest = a; }
    }
    return nearest;
}
bool Fight(Words& w)
{
    float within = 12.0f;
    std::string only;
    std::vector<int> opening, flee;     // animations (ts_Thread::label) in which it can be hurt, and in which it hurts
    std::vector<Keys> attack;           // what he presses beside the enemy in place of B
    float keep = 0.0f, reach = 1.8f;
    U16 run = 0;
    int charge = 0, aside = 0, jump = 0, before = -1, changed = 0;     // before: the animation that it played
    int most = 6000, alone = 0;
    Goal goal;
    bool hasGoal = false;
    while (w.More()) {
        std::string s = w.Next();
        if (s == "within") within = w.Number();
        else if (s == "only") only = w.Next();
        else if (s == "run") run = 0x40;
        else if (s == "reach") reach = w.Number();
        else if (s == "charge") charge = (int)w.Number();
        else if (s == "attack") {
            std::string keys = w.Next();
            std::replace(keys.begin(), keys.end(), ',', ' ');
            if (!Keys__Parse(keys, attack)) Fail("this is no input: " + keys);
        }
        else if (s == "keep") keep = w.Number();
        else if (s == "opening") opening.push_back((int)w.Number());
        else if (s == "aside") aside = (int)w.Number();
        else if (s == "jump") jump = (int)w.Number();
        else if (s == "flee") flee.push_back((int)w.Number());
        else if (s == "most") most = (int)w.Number();
        else if (s == "until") { goal = w.ReadGoal(); hasGoal = true; }
        else Fail(s + " is unknown in: " + w.line);
    }
    S8 x = 0, y = 0;
    PlayerView start = Player__Look();
    if (start.there) Nav__Make(start.pos, start.pos, 1.0f, 4.0f, within + 12.0f);
    CActor* last = 0;

    int since = 0;              // when he began with this enemy
    CActor* mapped = 0;
    Vec3f mappedAt(0.0f, 0.0f, 0.0f);
    int mappedTime = 0;
    bool way = false;
    NavWalker walker(1.8f, 7);
    for (int i = 0; i < most; i++) {
        PlayerView v = Player__Look();
        if (hasGoal && Goal__Reached(goal, v)) return true;
        CActor* enemy = v.there && v.control ? NearestEnemy(v.pos, within, only) : 0;
        if (v.there && v.control && !enemy && !hasGoal && ++alone > 90) return true;
        if (!enemy) { Give(!v.control && i % 40 < 4 ? 0x100 : 0, 0, 0); continue; }
        alone = 0;
        if (v.mode == AVATAR_MODE_LEDGE) { Give(i % 30 < 4 ? 0x100 : 0, 0, 100); continue; }
        if (enemy != last) { last = enemy; since = i; }
        float dx = enemy->pos.x - v.pos.x, dz = enemy->pos.z - v.pos.z, away = hypotf(dx, dz), up = enemy->pos.y - v.pos.y;
        if (keep > 0.0f) {
            const ts_Thread* t = enemy->ts ? enemy->ts->threads[TS_THREAD_ANIM] : 0;
            int now = t ? t->label & 0xFF00 : -1;
            auto is = [&](const std::vector<int>& labels) { return std::find(labels.begin(), labels.end(), now) != labels.end(); };
            if (sSay && now != before) printf("%lld: it plays %d, %.1f away, health %.2f\n", gRetraces, now, away, v.health);
            if (now != before) changed = i;
            before = now;
            if (!is(opening)) {
                bool back = is(flee) || away < keep - 0.8f;
                if (is(flee) && aside) { float t = dx; dx = dz * aside; dz = -t * aside; }
                else if (back) { dx = -dx; dz = -dz; }
                Player__Stick(dx, dz, back || away > keep + 0.5f ? 1.0f : 0.0f, &x, &y);
                if (!Nav__Ground(v.pos.x + dx / away * 1.5f, v.pos.y, v.pos.z + dz / away * 1.5f)) x = y = 0;
                Give(is(flee) && i - changed >= jump && i - changed < jump + 4 ? 0x100 : 0, x, y);
                continue;
            }
        }
        // Not beside it yet: along the way of a map that is made anew when the enemy has gone somewhere else.
        U16 step = 0;
        bool leads = false;
        if (away > 2.6f && keep == 0.0f) {
            if (enemy != mapped || hypotf(enemy->pos.x - mappedAt.x, enemy->pos.z - mappedAt.z) > 3.0f || i > mappedTime + 300) {
                mapped = enemy;
                mappedAt = enemy->pos;
                mappedTime = i;
                Vec3f floor = enemy->pos;
                way = Nav__Make(v.pos, floor, 1.5f, 6.0f, 14.0f);
                walker = NavWalker(1.8f, 7);
            }
            if (way) { leads = true; if (walker.Step(&x, &y)) step = 0x100; }
        }
        if (!leads) Player__Stick(dx, dz, 1.0f, &x, &y);
        if (leads) { Give(step | run, x, y); continue; }
        if (!attack.empty()) {
            const float off = remainderf(atan2f(dx, dz) - v.yaw, 6.2831853f);
            if (away < reach && fabsf(off) < 0.5f) {
                for (const Keys& k : attack) for (int n = 0; n < k.count; n++, i++) Give(k.buttons, k.x || k.y ? x : 0, k.x || k.y ? y : 0);
            } else if (v.ground && !Nav__Ground(v.pos.x + dx / away * 1.2f, v.pos.y, v.pos.z + dz / away * 1.2f)) Give(0, 0, 0);
            else Give(0, away < 1.5f ? x / 2 : x, away < 1.5f ? y / 2 : y);
            continue;
        }
        if (charge) {           // holds B on the way and lets go beside the enemy
            const int t = i % (charge + 40);
            Give(t < charge || away > 2.6f ? 0x200 : 0, away > 1.2f ? x : 0, away > 1.2f ? y : 0);
            continue;
        }
        bool near = away < 3.0f && fabsf(up) < 3.0f, edge = v.ground && !Nav__Ground(v.pos.x + dx / away * 1.5f, v.pos.y, v.pos.z + dz / away * 1.5f);
        bool shoot = !near && (edge || fabsf(up) > 3.0f || (i - since) % 480 > 300);
        Player__Stick(dx, dz, 1.0f, &x, &y);
        if (shoot || (edge && i % 14 >= 2)) {       // turns to it with a short push, then throws
            if (i % 60 >= 3) x = y = 0;
            Give(i % 60 >= 10 && i % 60 < 14 ? 0x800 : near && i % 14 < 4 ? 0x200 : 0, x, y);
        } else Give((near && i % 14 < 4 ? 0x200 : 0) | (near ? 0 : run), x, y);
    }
    return false;
}

// Each variant is played in a process of its own. The parent plays the input of the first one that reached all its goals.
bool PlayParts(const std::string& text, int* parts);
bool Vary(Words& w)
{
    struct Result { std::atomic<int> state; int parts; char line[200], end[200], keys[60000]; };
    const int count = (int)w.Number();
    std::string text = w.line.substr(w.line.find(w.w[1]) + w.w[1].size());
    Result* results = (Result*)mmap(0, sizeof(Result) * count, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (results == MAP_FAILED) Fail("no memory for vary");
    std::vector<pid_t> pids(count, 0);
    signal(SIGCHLD, SIG_DFL);
    fflush(0);
    int started = 0, found = -1, running = 0;
    auto finished = [&](int i) { return results[i].state != 0; };
    while (found < 0) {
        while (running < sJobs && started < count) {
            const int i = started++;
            pid_t pid = fork();
            if (!pid) {
                Driver__OwnFiles();
                Nav__OwnMap();
                if (!sSay) { int none = open("/dev/null", O_WRONLY); dup2(none, 1); }
                unsigned seed = 7919u * (i + 1);
                auto part = [&] { seed = seed * 1103515245u + 12345u; return (seed >> 16 & 0x7FFF) / 32767.0f; };
                std::string mine;
                for (size_t c = 0; c < text.size(); c++) {
                    if (text[c] == '?') {
                        char* end;
                        float a = strtof(&text[c + 1], &end), b = strtof(end + 1, &end);
                        char number[32];
                        snprintf(number, sizeof number, "%.2f", i ? a + (b - a) * part() : (a + b) / 2);
                        mine += number;
                        c = end - text.c_str() - 1;
                    } else mine += text[c];
                }
                const long long start = Driver__Given();
                bool good = PlayParts(mine, &results[i].parts);
                snprintf(results[i].line, sizeof results[i].line, "%s", mine.c_str());
                snprintf(results[i].end, sizeof results[i].end, "%lld: %s", gRetraces, Player__Text(Player__Look()).c_str());
                std::string keys = Keys__Text(Driver__Since(start));
                if (keys.size() >= sizeof results[i].keys) good = false;
                else memcpy(results[i].keys, keys.c_str(), keys.size() + 1);
                results[i].state = good ? 1 : 2;
                fflush(0);
                _exit(0);
            }
            if (pid < 0) { perror("fork"); break; }
            pids[i] = pid;
            running++;
        }
        if (!running) break;
        int status;
        pid_t ended = waitpid(-1, &status, 0);
        for (int i = 0; i < started; i++) if (pids[i] == ended) { running--; pids[i] = 0; if (!finished(i)) results[i].state = 2; }
        // The first one in their order, so that it does not depend on how fast each is.
        for (int i = 0; i < started && finished(i); i++) if (results[i].state == 1) { found = i; break; }
    }
    for (pid_t pid : pids) if (pid > 0) { kill(pid, SIGKILL); waitpid(pid, 0, 0); }     // ours, by their numbers
    std::vector<Keys> keys;
    if (found >= 0) Keys__Parse(results[found].keys, keys);
    if (found < 0) {        // how far they got, and what ended the best one
        std::map<int, int> reached;
        int best = 0;
        for (int i = 0; i < started; i++) { reached[results[i].parts]++; if (results[i].parts > results[best].parts) best = i; }
        for (auto& r : reached) printf("vary: %d of them did %d parts\n", r.second, r.first);
        printf("vary: the best was%s\nvary: %s\n", results[best].line, results[best].end);
    }
    munmap(results, sizeof(Result) * count);
    printf("vary: %s %d of %d\n", found >= 0 ? "variant" : "none in", found >= 0 ? found : started, count);
    if (found < 0) return false;
    PlayKeys(keys);
    return true;
}

// Is what the line wants true now?
bool IsReached(Words w)
{
    std::string what = w.Next();
    if (what == "vary") {               // the goal of its last line
        size_t last = w.line.rfind(" / ");
        size_t from = last != std::string::npos ? last + 3 : w.line.find(w.w[1]) + w.w[1].size();
        std::string text = w.line.substr(from), plain;
        for (size_t c = 0; c < text.size(); c++) {          // ?A:B is A
            if (text[c] == '?') continue;
            if (text[c] == ':') { while (c + 1 < text.size() && text[c + 1] != ' ') c++; continue; }
            plain += text[c];
        }
        return IsReached(Words(plain));
    }
    PlayerView v = Player__Look();
    if (w.line.find(" partial ") != std::string::npos) return true;
    if (what == "until" || what == "find" || what == "expect") {
        Goal goal = w.ReadGoal();
        return goal.kind == Goal::kMoved || Goal__Reached(goal, v);     // how far something has moved since then nobody knows any more
    }
    if (what == "meet") {
        CActor* a = Player__FindActor(w.Next().c_str());
        float within = 1.5f;
        while (w.More()) if (w.Next() == "within") within = w.Number();
        return a && v.there && hypotf(a->pos.x - v.pos.x, a->pos.z - v.pos.z) <= within + 0.5f;
    }
    if (what == "go") {
        float x = w.Number(), y = w.Number(), z = w.Number(), within = 1.5f;
        while (w.More()) { std::string s = w.Next(); if (s == "run" || s == "dry") continue; float value = w.Number(); if (s == "within") within = value; }
        return v.there && v.ground && hypotf(x - v.pos.x, z - v.pos.z) <= within && fabsf(y - v.pos.y) < 6.0f;
    }
    if (w.line.find(" anyhow") != std::string::npos) return true;
    if (what == "walk") {
        float x = w.Number(), z = w.Number(), within = 1.0f;
        while (w.More()) if (w.Next() == "within") within = w.Number();
        return v.there && hypotf(x - v.pos.x, z - v.pos.z) <= within + 0.5f;
    }
    if (what == "fight") {
        float within = 12.0f;
        std::string only;
        while (w.More()) {
            std::string s = w.Next();
            if (s == "within") within = w.Number();
            else if (s == "only") only = w.Next();
            else if (s == "until") return Goal__Reached(w.ReadGoal(), v);
        }
        return v.there && !NearestEnemy(v.pos, within, only);
    }
    return true;
}
// One or more lines with " / " between them, without anything known about them.
bool PlayLine(Line& line);
bool PlayParts(const std::string& text, int* parts)
{
    size_t at = 0;
    while (at <= text.size()) {
        size_t end = text.find(" / ", at);
        std::string one = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
        Line line = { one, {} };
        if (!PlayLine(line)) return false;
        ++*parts;
        if (end == std::string::npos) break;
        at = end + 3;
    }
    return true;
}

// Plays one line, with the input that it had the last time if that is known; false if it did not reach its goal.
bool PlayLine(Line& line)
{
    Words w(line.text);
    if (!w.More()) return true;
    std::string what = w.Next();
    bool good = true;
    const long long start = Driver__Given();
    const bool known = !line.keys.empty();
    if (what == "list") LevelList__Write(w.Next());
    else if (what == "stop") End(0);
    else if (known) {
        PlayKeys(line.keys);
        good = IsReached(Words(line.text));
    }
    else if (what == "wait") { int count = (int)w.Number(); for (long long end = gRetraces + count; gRetraces < end;) Give(0, 0, 0); }
    else if (what == "press") {
        U16 buttons;
        if (!Keys__Buttons(w.Next(), buttons)) Fail("no buttons in: " + w.line);
        int count = w.More() ? (int)w.Number() : 4;
        for (int i = 0; i < count; i++) Give(buttons, 0, 0);
        for (int i = 0; i < count; i++) Give(0, 0, 0);
    }
    else if (what == "keys") {}
    else if (what == "expect") good = IsReached(Words(line.text));
    else if (what == "play") {
        std::vector<Keys> keys;
        if (!Keys__Parse(line.text.substr(line.text.find("play") + 4), keys)) Fail("this is no input: " + line.text);
        PlayKeys(keys);
    }
    else if (what == "until") good = Until(w);
    else if (what == "walk") good = Walk(w, false);
    else if (what == "meet") good = Walk(w, true);
    else if (what == "go") good = Go(w);
    else if (what == "flea") good = Flea(w);
    else if (what == "take") good = Take(w);
    else if (what == "vary") good = Vary(w);
    else if (what == "fight") good = Fight(w);
    else if (what == "find") good = Find(w);
    else Fail("unknown: " + line.text);
    if (known && !good && !sPlayOnly) {
        printf("%lld: the known input does not reach the goal any more: %s\n", gRetraces, line.text.c_str());
        Words again(line.text);
        again.Next();
        good = what == "until" ? Until(again) : what == "walk" || what == "meet" ? Walk(again, what == "meet") : what == "go" ? Go(again) : what == "flea" ? Flea(again) : what == "take" ? Take(again) : what == "vary" ? Vary(again) : what == "fight" ? Fight(again) : what == "find" ? Find(again) : false;
    }
    if (!known || (good && !sPlayOnly)) line.keys = Driver__Since(start);
    printf("%lld: %s%s: %s\n", gRetraces, good ? "" : "NOT REACHED ", line.text.c_str(), Player__Text(Player__Look()).c_str());
    if (good && sSave) WriteRoute();
    return good;
}

std::string ReadLine(int from)          // letter by letter, because other processes read the rest
{
    std::string line;
    char c;
    while (read(from, &c, 1) == 1 && c != '\n') line += c;
    return line;
}
// Every line that was good has a process of its own, which waits as long as the lines behind it are there.
[[noreturn]] void Live()
{
    enum { kQuit = 7, kAnew = 8 };
    std::vector<Line> waiting;          // from the file, not yet played
    waiting.swap(sLines);
    std::reverse(waiting.begin(), waiting.end());
    int from = open(sLive, O_RDWR), depth = 0;
    if (from < 0) Fail(std::string(sLive) + " cannot be read");
    for (;;) {
        Line line;
        std::string what, more;
        if (!waiting.empty()) { line = waiting.back(); waiting.pop_back(); }
        else {
            printf("READY %d: %s\n", depth, Player__Text(Player__Look()).c_str());
            fflush(0);
            line.text = ReadLine(from);
            std::istringstream words(line.text);
            words >> what;
            std::getline(words >> std::ws, more);
            if (what.empty()) continue;
            if (what == "quit") { fflush(0); _exit(kQuit); }
            if (what == "say") { sSay = atoi(more.c_str()); continue; }
            if (what == "undo") { if (depth) _exit(0); continue; }
            if (what == "trace") { sTrace = more; gScriptTrace = more == "off" ? 0 : Trace; continue; }
            if (LevelList__Show(what, more)) continue;
            if (what == "tape") { WriteTape(more); continue; }
            if (what == "map") {        // "map FILE X Y Z [MARGIN [dry]]"
                std::istringstream in(more);
                std::string file;
                Vec3f to = Player__Look().pos;
                float margin = 40.0f;
                in >> file >> to.x >> to.y >> to.z >> margin;
                std::string dry;
                gNavWet = in >> dry && dry == "dry" ? 60.0f : 1.2f;
                Nav__Make(Player__Look().pos, to, 2.0f, 2.0f, margin);
                Nav__Write(file, to);
                continue;
            }
        }
        fflush(0);
        signal(SIGCHLD, SIG_DFL);
        pid_t pid = fork();
        if (pid < 0) { perror("fork"); _exit(kQuit); }
        if (!pid) {
            Driver__OwnFiles();
            depth++;
            if (what == "file") { sRoute = more; sLines.clear(); }
            else {
                sLines.push_back(line);
                sPlayOnly = !line.keys.empty();
                bool good = PlayLine(sLines.back());
                sPlayOnly = false;
                if (!good) { fflush(0); _exit(line.keys.empty() ? 0 : kAnew); }
            }
            if (waiting.empty()) WriteRoute();
            continue;
        }
        int status = 0;
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
        if (WIFEXITED(status) && WEXITSTATUS(status) == kQuit) _exit(kQuit);
        if (WIFEXITED(status) && WEXITSTATUS(status) == kAnew) {        // what was known does not lead there any more: from here, but without it
            line.keys.clear();
            waiting.push_back(line);
            continue;
        }
        if (!WIFEXITED(status) || WEXITSTATUS(status)) printf("the line ended its process: %s %d\n", WIFEXITED(status) ? "exit code" : "signal", WIFEXITED(status) ? WEXITSTATUS(status) : WTERMSIG(status));
        if (!waiting.empty()) {         // one of the file failed: what was behind it is kept beside it
            std::vector<Line> good = sLines;
            std::string route = sRoute;
            sLines.assign(waiting.rbegin(), waiting.rend());
            sLines.insert(sLines.begin(), line);
            sRoute += ".rest";
            if (access(sRoute.c_str(), F_OK)) WriteRoute();
            sLines = good;
            sRoute = route;
            waiting.clear();
        }
        WriteRoute();
        printf("back\n");
    }
}

void Play()
{
    Say();
    for (const std::string& route : sRoutes) {
        sRoute = route;
        sPlayOnly = sOnlyPlay || route != sRoutes.back();
        ReadRoute();
        if (sLive && !sPlayOnly) Live();
        for (Line& line : sLines) if (!PlayLine(line)) End(1);
    }
    End(0);
}

void OnRetrace()
{
    if (sState) StateLine__Write(sState);
    if (gGame && !gShowMovies) gGame->idleTime = 0;         // as in tape_run
    if (gGame && !gWorld && sStart) gGame->setup.state = SETUP_LEVEL;
}

__attribute__((no_sanitize("undefined"))) void Trace(ts_Actor* ts, int thread, int import)
{
    ts_Thread* t = ts->threads[thread];
    auto name = gNames.find((U32)t->script->imports[import].nameHash);
    std::string line = name == gNames.end() ? "?" : name->second;
    line += "(";
    for (int i = t->sp; i >= 0 && i > t->sp - 6; i--) {
        char b[64];
        U32 cell;
        memcpy(&cell, &t->stack[i], 4);
        int type = t->stackTypes[i];
        if (type == TS_FLOAT) snprintf(b, sizeof b, "%g", t->stack[i]);
        else if (type >= TS_STRING && type <= TS_HEAP_STRING && cell) snprintf(b, sizeof b, "\"%.40s\"", PORT_PTR(char, (S32)cell));
        else snprintf(b, sizeof b, "%d", (int)cell);
        line += std::string(i == t->sp ? "" : ", ") + b;
    }
    line = std::string(ts->Name()) + "." + std::to_string(thread) + " " + line;
    if (sTrace.empty() || sTrace == "on" || line.find(sTrace) != std::string::npos) printf("%lld:   %s)\n", gRetraces, line.c_str());
}
void ReadNames(const char* path)
{
    FILE* f = fopen(path, "r");
    if (!f) Fail(std::string(path) + " cannot be read");
    unsigned hash;
    char name[200];
    while (fscanf(f, "%x %199s", &hash, name) == 2) gNames[hash] = name;
    fclose(f);
}
}

int main(int argc, char** argv)
{
    UnitOrder__Check();
    const char* card = 0;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&] { if (++i == argc) Fail("a value is missing behind " + a); return argv[i]; };
        if (a == "--save") sSave = true;
        else if (a == "--play") sOnlyPlay = true;
        else if (a == "--live") sLive = next();
        else if (a == "--tape") sTape = next();
        else if (a == "--state") { sState = fopen(next(), "w"); if (!sState) Fail(std::string(argv[i]) + " cannot be written"); fputs(STATE_LINE_HEAD "\n", sState); }
        else if (a == "--card") card = next();
        else if (a == "--level") sStart = next();
        else if (a == "--say") sSay = atoi(next());
        else if (a == "--jobs") sJobs = atoi(next());
        else if (a == "--crashes") sCrashes = next();
        else if (a == "--scripts") ReadNames(next());
        else if (a == "--movies") { std::string how = next(); if (!ShowMovies__Set(how)) Fail("--movies wants decoded, blank or skipped, not " + how); }
        else if (a[0] == '-') Fail("unknown option " + a);
        else if (!sImage) sImage = argv[i];
        else sRoutes.push_back(a);
    }
    if (sState && !sOnlyPlay) Fail("--state wants --play as well");
    if (sRoutes.empty()) Fail("usage: route_run IMAGE ROUTE [options]; the head of route_run.cpp explains them");
    setvbuf(stdout, 0, _IOLBF, 0);
    Disc__Open(sImage);
    if (!gShowMovies) Disc__HideMovies();
    if (card) { std::string error = Card__Insert(card); if (!error.empty()) Fail(error); }
    if (!gNames.empty() && !sLive) gScriptTrace = Trace;
    Retrace__On(kRetraceTest, OnRetrace);
    Driver__Start(Play);
    if (sStart) {
        int level = CGameMgr__FindLevel(gGame, sStart);
        if (level < 0) Fail(std::string("the game has no level ") + sStart);
        gSkipTitle = 1;
        gLevelRequest.level = level;
    }
    Threads__Run([] {
        static char name[] = "tak2";
        char* arguments[] = { name, 0 };
        Game__Main(1, arguments);
    });
    Fail("the game has left its main or asked for a reset");
}
