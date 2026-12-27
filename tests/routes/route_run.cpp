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
//   walk X Z [within R] [most N] [with BUTTONS]    straight there
//   find GOAL [OPTION VALUE...]   searches: toward "X Y Z" or @ACTOR, seconds, grid, moves, short, long, up, most, seed, health, stay 1, falls 1, margin, never GOAL
//   fight [only NAME] [within R] [until GOAL] [most N]     goes to the nearest enemy and hits it, until none is left within R (12) or the goal is reached.
//        keep D opening ANIMATION flee ANIMATION     stays at this distance until it plays an animation in which it can be hurt, and runs from others;
//        aside 1 or -1: runs to the side; jump N: jumps N retraces after that begins
//   expect GOAL                   has to be true now
//   keys                          only the input below it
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
#include <errno.h>
#include <fcntl.h>
#include <map>
#include <math.h>
#include <signal.h>
#include <sstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
bool Walk(Words& w)
{
    float x = w.Number(), z = w.Number(), within = 1.0f;
    int most = 1200;
    U16 buttons = 0;
    while (w.More()) {
        std::string s = w.Next();
        if (s == "within") within = w.Number();
        else if (s == "most") most = (int)w.Number();
        else if (s == "with") { if (!Keys__Buttons(w.Next(), buttons)) Fail("no buttons in: " + w.line); }
        else Fail(s + " is unknown in: " + w.line);
    }
    S8 sx = 0, sy = 0;
    for (int i = 0; i < most; i++) {
        PlayerView v = Player__Look();
        if (!v.there) return false;
        float dx = x - v.pos.x, dz = z - v.pos.z, away = hypotf(dx, dz);
        if (away <= within) return true;
        if (i % 4 == 0) Player__Stick(dx, dz, away < 1.5f ? 0.6f : 1.0f, &sx, &sy);
        Give(i % 14 < 4 ? buttons : 0, sx, sy);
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
        else if (s == "margin") o.margin = w.Number();
        else if (s == "falls") o.falls = w.Number() != 0;
        else if (s == "never") o.never.push_back(w.ReadGoal());
        else Fail(s + " is unknown in: " + w.line);
    }
    std::vector<Keys> way;
    if (!Search__Find(goal, o, way)) return false;
    PlayKeys(way);
    if (!Goal__Reached(goal, Player__Look())) { printf("%lld: the way that was found does not reach the goal when it is played again\n", gRetraces); return false; }
    return true;
}

CActor* NearestEnemy(const Vec3f& at, float within, const std::string& name)
{
    CActor* nearest = 0;
    for (ActorListNode* n = gActorMgr->protagonists.head; n; n = n->next) {
        CActor* a = n->actor;
        if (!IsType(a, kClass_Fighter) || !((CSimple*)a)->envActive || ((CFighter*)a)->IsDead() || (!name.empty() && !Player__HasName(a, name.c_str()))) continue;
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
    float keep = 0.0f;
    int aside = 0, jump = 0, before = -1, changed = 0;     // before: the animation that it played
    int most = 6000, alone = 0;
    Goal goal;
    bool hasGoal = false;
    while (w.More()) {
        std::string s = w.Next();
        if (s == "within") within = w.Number();
        else if (s == "only") only = w.Next();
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
    if (start.there) Nav__Make(start.pos, start.pos, 1.0f, within + 12.0f);
    CActor* last = 0;

    int since = 0;              // when he began with this enemy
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
        bool near = away < 3.0f && fabsf(up) < 3.0f, edge = v.ground && !Nav__Ground(v.pos.x + dx / away * 1.5f, v.pos.y, v.pos.z + dz / away * 1.5f);
        bool shoot = !near && (edge || fabsf(up) > 3.0f || (i - since) % 480 > 300);
        Player__Stick(dx, dz, 1.0f, &x, &y);
        if (shoot || (edge && i % 14 >= 2)) {       // turns to it with a short push, then throws
            if (i % 60 >= 3) x = y = 0;
            Give(i % 60 >= 10 && i % 60 < 14 ? 0x800 : near && i % 14 < 4 ? 0x200 : 0, x, y);
        } else Give(near && i % 14 < 4 ? 0x200 : 0, x, y);
    }
    return false;
}

// Is what the line wants true now?
bool IsReached(Words w)
{
    std::string what = w.Next();
    PlayerView v = Player__Look();
    if (what == "until" || what == "find" || what == "expect") return Goal__Reached(w.ReadGoal(), v);
    if (what == "walk") { float x = w.Number(), z = w.Number(); return v.there && hypotf(x - v.pos.x, z - v.pos.z) <= 1.5f; }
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
    else if (what == "until") good = Until(w);
    else if (what == "walk") good = Walk(w);
    else if (what == "fight") good = Fight(w);
    else if (what == "find") good = Find(w);
    else Fail("unknown: " + line.text);
    if (known && !good && !sPlayOnly) {
        printf("%lld: the known input does not reach the goal any more: %s\n", gRetraces, line.text.c_str());
        Words again(line.text);
        again.Next();
        good = what == "until" ? Until(again) : what == "walk" ? Walk(again) : what == "fight" ? Fight(again) : what == "find" ? Find(again) : false;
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
            if (what == "map") {        // "map FILE X Y Z [MARGIN]"
                std::istringstream in(more);
                std::string file;
                Vec3f to = Player__Look().pos;
                float margin = 40.0f;
                in >> file >> to.x >> to.y >> to.z >> margin;
                Nav__Make(Player__Look().pos, to, 2.0f, margin);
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
