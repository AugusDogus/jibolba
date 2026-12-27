#include "search.h"
#include "driver.h"
#include "nav.h"
#include "game/avatar.h"
#include "sdk/vi.h"
#include <algorithm>
#include <atomic>
#include <errno.h>
#include <map>
#include <math.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

// One process is one place that has been reached: it waits there, and for each try from there it divides itself. The first process only plans.
// They talk through memory that all of them share.
namespace {
enum { kSlots = 500, kMostKeys = 600, kSettle = 90, kLongestScene = 3000, kStuckSeconds = 40 };
enum Status { kFree, kRunning, kWaiting, kReached, kDropped, kCrashed };

struct Move { char kind; float x, z; int length, first, second; unsigned seed; };
struct Slot {
    sem_t go;
    pid_t pid;
    int next;               // the slot for the process that starts now, -1: end
    Move move;
    std::atomic<int> status;
    int signal;
    double since;
    PlayerView view;
    FoeView foes;
    long long retrace;
    int length, keyCount;
    Keys keys[kMostKeys];
};
struct Shared {
    sem_t done;
    std::atomic<unsigned> ended;
    std::atomic<long long> played;      // retraces of all tries
    int ring[4096];
    Slot slots[kSlots];
};
struct Node { int parent, slot, tries, length; float away; PlayerView view; std::vector<Keys> keys; Move move; FoeView foes; long long retrace; };

Shared* sShared;
Goal sGoal;
SearchOptions sOptions;
float sMostHealth;          // his health in the retrace before
int sMe;                    // the slot of this process
char sSignalStack[64 << 10];

double Now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
void Tell(int status)
{
    sShared->slots[sMe].status = status;
    sShared->ring[sShared->ended++ % 4096] = sMe;
    sem_post(&sShared->done);
}
void OnSignal(int number) { sShared->slots[sMe].signal = number; Tell(kCrashed); _exit(1); }

unsigned Next(unsigned& seed) { seed = seed * 1103515245u + 12345u; return seed >> 16 & 0x7FFF; }
float Part(unsigned& seed) { return Next(seed) / 32767.0f; }

// ---- One try ----
// Gives one retrace to the game. False if the try is over.
bool Act(U16 buttons, int x, int y)
{
    Slot& me = sShared->slots[sMe];
    Keys k = { 1, buttons, (S8)x, (S8)y };
    if (me.keyCount && Keys__Same(me.keys[me.keyCount - 1], k)) me.keys[me.keyCount - 1].count++;
    else if (me.keyCount == kMostKeys) return false;
    else me.keys[me.keyCount++] = k;
    long long before = gRetraces;
    Driver__Give(k);
    if (gRetraces > before + 1) me.keys[me.keyCount - 1].count += (int)(gRetraces - before - 1);
    me.length += (int)(gRetraces - before);
    sShared->played += gRetraces - before;
    return true;
}
struct Over { int status; };
int Look(PlayerView& v)
{
    Vec3f before = v.pos;
    bool was = v.there;
    v = Player__Look();
    // A fall to death puts him back to the last spawn point.
    if (!sOptions.falls && was && v.there && v.health < sMostHealth - 0.01f && hypotf(v.pos.x - before.x, v.pos.z - before.z) > 5.0f) return kDropped;
    if (v.there) sMostHealth = v.health;
    if (!sOptions.falls && v.there && (v.mode == AVATAR_MODE_DEAD || (v.mode == AVATAR_MODE_NONE && !Player__InScene()))) return kDropped;
    // Not in the middle of a jump: he could fall to his death from there.
    if (Goal__Reached(sGoal, v) && (v.ground || !v.there || Player__InScene() || v.mode != AVATAR_MODE_ROAM || sGoal.kind == Goal::kLevel)) return kReached;
    for (const Goal& g : sOptions.never) if (Goal__Reached(g, v)) return kDropped;
    if (v.there && (v.mode == AVATAR_MODE_DEAD || v.health < sOptions.leastHealth)) return kDropped;
    return kRunning;
}

int Try(const Move& m)
{
    Slot& me = sShared->slots[sMe];
    PlayerView v = Player__Look();
    sMostHealth = v.health;
    const int mode = v.mode, level = v.level;
    unsigned seed = m.seed;
    S8 x = 0, y = 0;
    int status = Look(v), anyX = 0, anyY = 0;
    U16 any = 0;
    NavWalker walker(1.5f + m.x * m.x * 2.0f, m.seed);
    for (int i = 0; i < m.length + kSettle && status == kRunning; i++) {
        if (i >= m.length && (v.ground || v.mode != AVATAR_MODE_ROAM || !v.there)) break;      // he comes down first
        U16 buttons = 0;
        if (v.there) {
            float dx = m.x, dz = m.z;
            if (m.kind == 't' || m.kind == 'T' || m.kind == 'G') { dx = sOptions.target.x - v.pos.x; dz = sOptions.target.z - v.pos.z; }
            if (i % 6 == 0) Player__Stick(dx, dz, 1.0f, &x, &y);
        }
        if (!sOptions.beat.empty() && v.there && strchr("eqcxka", m.kind)) {
            FoeView f = Player__Foes(sOptions.beat.c_str());
            if (f.nearest) {
                float dx = f.nearest->pos.x - v.pos.x, dz = f.nearest->pos.z - v.pos.z;
                if (m.kind == 'a') { dx = -dx + m.x * f.away; dz = -dz + m.z * f.away; }
                Player__Stick(dx, dz, 1.0f, &x, &y);
                if ((m.kind == 'q' && i > 5) || (m.kind != 'a' && f.away < 0.9f)) x = y = 0;
            }
        }
        const int press = 4;
        auto at = [&](int start) { return i >= start && i < start + press; };
        switch (m.kind) {
        case 'j': if (at(m.first)) buttons = 0x100; break;
        case 'd': case 'T': if (at(m.first) || at(m.first + 8 + m.second)) buttons = 0x100; break;
        case 'g': case 'G': if (at(m.first) || i >= m.first + 8 + m.second) buttons = 0x100; break;
        case 'u': if (i < 8) x = y = 0; if (at(4)) buttons = 0x400; if (i < 12) x = y = 0; break;
        case 'b': if (at(m.first)) buttons = 0x200; break;
        case 'B': if (i % 14 < 4) buttons = 0x200; break;
        case 'y': if (at(m.first)) buttons = 0x800; break;
        case 'Y': case 'D':
            if (at(m.first)) buttons = 0x100;
            if (at(m.first + 6 + m.second)) buttons = m.kind == 'Y' ? 0x800 : 0x200;
            if (i > m.first + 6 && sOptions.hasTarget) { Player__Stick(sOptions.target.x - v.pos.x, sOptions.target.z - v.pos.z, 1.0f, &x, &y); }
            break;
        case 'l': buttons = 0x40; break;
        case 'w': x = y = 0; break;
        case 'e': if (i % 14 < 4) buttons = 0x200; break;
        case 'q': if (at(8)) buttons = 0x800; break;
        case 'c': if (i < 60) buttons = 0x200; break;
        case 'x': if (at(m.first)) buttons = 0x200; if (at(m.first + 10)) buttons = 0x400; break;
        case 'k': if (at(m.first) || at(m.first + 14)) buttons = 0x100; if (at(m.first + 26)) buttons = 0x200; break;
        case 'a': if (m.second > 13 && at(m.first)) buttons = 0x100; break;
        case 'n': if (walker.Step(&x, &y)) buttons = 0x100; break;
        case 's':
            if (i % 15 == 0) { anyX = (int)(Part(seed) * 200) - 100; anyY = (int)(Part(seed) * 200) - 100; any = Next(seed) % 2 ? 0 : 0x100 << Next(seed) % 4; if (Next(seed) % 6 == 0) any |= 0x40; }
            x = anyX; y = anyY; buttons = any;
            break;
        }
        if (!Act(buttons, x, y)) break;
        status = Look(v);
        // Scenes, messages and other levels: wait, and press A now and then, which ends most of them.
        for (int n = 0; status == kRunning && !v.control; n++) {
            if (n == kLongestScene) return kDropped;
            if (!Act(n % 40 >= 30 && n % 40 < 34 ? 0x100 : 0, 0, 0)) return kDropped;
            status = Look(v);
        }
    }
    me.view = v;
    me.retrace = gRetraces;
    if (!sOptions.beat.empty()) me.foes = Player__Foes(sOptions.beat.c_str());
    if (status == kRunning && (v.level != level || (sOptions.stay && v.mode != mode))) return kDropped;
    return status == kRunning ? kWaiting : status;
}

// The life of a process: it goes on from here once for each order that it gets.
void Wait()
{
    for (;;) {
        Slot& me = sShared->slots[sMe];
        while (sem_wait(&me.go)) {}
        int next = me.next;
        if (next < 0) _exit(0);
        pid_t pid = fork();
        if (pid < 0) { sShared->slots[next].signal = -errno; int mine = sMe; sMe = next; Tell(kCrashed); sMe = mine; continue; }
        if (pid) continue;
        sMe = next;
        Driver__OwnFiles();
        Slot& child = sShared->slots[next];
        child.pid = getpid();
        int status = Try(child.move);
        Tell(status);
        if (status != kWaiting) _exit(0);
    }
}

// ---- The plan ----
std::vector<Node> sNodes;
float sFoesAtFirst, sHealthAtFirst;
long long sFirstRetrace;
std::string CellOf(const PlayerView& v, const FoeView& f, long long retrace)
{
    char b[160];
    auto cell = [](float f) { return (int)floorf(f / sOptions.grid); };
    snprintf(b, sizeof b, "%d %d %d %d.%d %d %d", cell(v.pos.x), cell(v.pos.y), cell(v.pos.z), v.mode, v.state, v.guise, v.hand);
    if (!sOptions.beat.empty()) snprintf(b, sizeof b, "%d %d  %d %d  %lld %d", (int)floorf(v.pos.x / 3), (int)floorf(v.pos.z / 3), (int)lrintf(f.health * 50), (int)lrintf(v.health * 20), retrace / 40, f.state);
    if (sOptions.survive) snprintf(b, sizeof b, "%d %d %d  %d  %lld", (int)floorf(v.pos.x / sOptions.grid), (int)floorf(v.pos.y / sOptions.grid), (int)floorf(v.pos.z / sOptions.grid), (int)lrintf(v.health * 20), retrace / 30);
    return b;
}
float Away(const PlayerView& v, const FoeView& f, long long retrace)
{
    if (sOptions.survive) return fmaxf(3000.0f - 0.1f * (retrace - sFirstRetrace) + (sHealthAtFirst - v.health) * 150.0f, 1.0f);
    if (!sOptions.beat.empty()) return f.health / (sFoesAtFirst > 0 ? sFoesAtFirst : 1.0f) * 100.0f + f.away * 0.5f + (1.5f - v.health) * 60.0f;
    if (!sOptions.hasTarget) return 0.0f;
    if (Nav__There()) return Nav__Away(v.pos);
    float x = v.pos.x - sOptions.target.x, y = (v.pos.y - sOptions.target.y) * sOptions.up, z = v.pos.z - sOptions.target.z;
    return sqrtf(x * x + y * y + z * z);
}
std::vector<Keys> WayTo(int node, const Slot* last)
{
    std::vector<int> chain;
    for (int n = node; n > 0; n = sNodes[n].parent) chain.push_back(n);
    std::vector<Keys> way;
    for (size_t i = chain.size(); i--;) for (const Keys& k : sNodes[chain[i]].keys) Keys__Add(way, k);
    if (last) for (int i = 0; i < last->keyCount; i++) Keys__Add(way, last->keys[i]);
    return way;
}
void KeepCrash(const Slot& slot, int parent)
{
    static int count;
    if (sOptions.crashes.empty() || count >= 20) return;
    std::vector<Keys> all = gGiven;
    for (const Keys& k : WayTo(parent, &slot)) Keys__Add(all, k);
    std::string path = sOptions.crashes + "/crash" + std::to_string(++count) + "_signal" + std::to_string(slot.signal) + ".keys";
    if (FILE* f = fopen(path.c_str(), "w")) { fprintf(f, "%s\n", Keys__Text(all).c_str()); fclose(f); }
    printf("search: signal %d, the input is in %s\n", slot.signal, path.c_str());
}
}

bool Search__Find(const Goal& goal, const SearchOptions& options, std::vector<Keys>& way)
{
    way.clear();
    sGoal = goal;
    sOptions = options;
    if (goal.kind == Goal::kNear && !options.hasTarget) { sOptions.hasTarget = true; sOptions.target = goal.at; }
    if (Goal__Reached(goal, Player__Look())) return true;
    Nav__Forget();
    if (sOptions.hasTarget && sOptions.margin > 0.0f) Nav__Make(Player__Look().pos, sOptions.target, goal.kind == Goal::kNear ? goal.radius : 2.0f, goal.kind == Goal::kNear ? goal.height : 4.0f, sOptions.margin);
    fflush(0);
    if (!sShared) {
        sShared = (Shared*)mmap(0, sizeof(Shared), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (sShared == MAP_FAILED) { perror("search: shared memory"); return false; }
    }
    sem_init(&sShared->done, 1, 0);
    sShared->ended = 0;
    sShared->played = 0;
    for (Slot& s : sShared->slots) { sem_init(&s.go, 1, 0); s.status = kFree; s.pid = 0; }
    signal(SIGCHLD, SIG_IGN);

    sNodes.clear();
    sNodes.push_back({ -1, 0, 0, 0, 0.0f, Player__Look(), {}, {}, {}, gRetraces });
    if (!options.beat.empty()) sNodes[0].foes = Player__Foes(options.beat.c_str());
    sFoesAtFirst = sNodes[0].foes.health;
    sHealthAtFirst = sNodes[0].view.health;
    sFirstRetrace = gRetraces;
    sNodes[0].away = Away(sNodes[0].view, sNodes[0].foes, gRetraces);
    std::map<std::string, int> cells;
    cells[CellOf(sNodes[0].view, sNodes[0].foes, sNodes[0].retrace)] = 0;
    std::vector<int> parentOf(kSlots, -1);
    const pid_t planner = getpid();
    sShared->slots[0].status = kWaiting;
    pid_t first = fork();
    if (first < 0) { perror("search: fork"); return false; }
    if (!first) {
        Driver__OwnFiles();
        sMe = 0;
        stack_t stack = {};
        stack.ss_sp = sSignalStack;
        stack.ss_size = sizeof sSignalStack;
        sigaltstack(&stack, 0);
        struct sigaction action = {};
        action.sa_handler = OnSignal;
        action.sa_flags = SA_ONSTACK;
        for (int s : { SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGFPE, SIGTRAP }) sigaction(s, &action, 0);
        Wait();
    }
    sShared->slots[0].pid = first;
    (void)planner;

    unsigned seed = options.seed;
    const double start = Now();
    double said = start;
    unsigned taken = 0;
    int running = 0, tries = 0, reached = -1, closest = 0;
    auto end = [&](int slot) {
        Slot& s = sShared->slots[slot];
        if (s.pid) kill(s.pid, SIGKILL);        // one of ours, by its number
        s.pid = 0;
        s.status = kFree;
        while (!sem_trywait(&s.go)) {}
    };
    std::vector<int> living(1, 0);              // the nodes whose process still waits
    while (reached < 0 && Now() - start < options.seconds && !living.empty()) {
        while (running < options.jobs) {
            // Of a few by chance the one that is nearest and least tried, or only the least tried.
            bool greedy = sOptions.survive ? Next(seed) % 100 < 85 : !sOptions.beat.empty() ? Next(seed) % 100 < 80 : sOptions.hasTarget && Next(seed) % 100 < 60;
            int chosen = -1;
            float best = 0;
            for (int i = 0; i < (greedy ? 12 : 6); i++) {
                int n = living[Next(seed) % living.size()];
                const Node& node = sNodes[n];
                float cost = greedy && sOptions.survive ? node.away + 12.0f * node.tries : greedy ? (node.away + 1.0f) * (1.0f + (sOptions.beat.empty() ? 0.12f : 0.05f) * node.tries) : node.tries + node.length * 0.0005f;
                if (chosen < 0 || cost < best) { chosen = n; best = cost; }
            }
            int free = -1;
            for (int i = 1; i < kSlots && free < 0; i++) if (sShared->slots[i].status == kFree) free = i;
            if (free < 0) {
                // The one that promises least goes, but never the first.
                int worst = -1;
                float most = -1;
                for (int i = 0; i < 40; i++) {
                    int n = living[Next(seed) % living.size()];
                    if (!n || n == chosen) continue;
                    float cost = (sNodes[n].away + 5.0f) * (1.0f + 0.3f * sNodes[n].tries);
                    if (cost > most) { most = cost; worst = n; }
                }
                if (worst < 0) break;
                free = sNodes[worst].slot;
                end(free);
                sNodes[worst].slot = -1;
                living.erase(std::find(living.begin(), living.end(), worst));
            }
            Node& from = sNodes[chosen];
            from.tries++;
            Slot& s = sShared->slots[free];
            Move& m = s.move;
            m.kind = options.moves[Next(seed) % options.moves.size()];
            if (m.kind == 't' && Next(seed) % 3 == 0 && options.moves.find('d') != std::string::npos) m.kind = 'T';
            if ((m.kind == 't' || m.kind == 'T' || m.kind == 'G') && !sOptions.hasTarget) m.kind = 'r';
            float angle = Part(seed) * 6.2831853f;
            if (sOptions.hasTarget && Next(seed) % 2)       // more or less towards the target
                angle = atan2f(sOptions.target.x - from.view.pos.x, sOptions.target.z - from.view.pos.z) + (Part(seed) - 0.5f) * 1.6f;
            m.x = sinf(angle);
            m.z = cosf(angle);
            if (m.kind == 'n' && !Nav__There()) m.kind = 'r';
            m.length = options.shortest + (int)(Part(seed) * (options.longest - options.shortest));
            if (m.kind == 'n') m.length = 40 + (int)(Part(seed) * 260);
            m.first = Next(seed) % (m.length / 2 + 1);
            m.second = Next(seed) % 26;
            m.seed = Next(seed);
            s.length = s.keyCount = s.signal = 0;
            s.pid = 0;
            s.since = Now();
            s.status = kRunning;
            parentOf[free] = chosen;
            sShared->slots[from.slot].next = free;
            sem_post(&sShared->slots[from.slot].go);
            // The order has to be read before the next one can be given to the same process.
            for (int i = 0; i < 20000 && !s.pid && s.status == kRunning; i++) usleep(50);
            running++;
            tries++;
        }
        timespec until;
        clock_gettime(CLOCK_REALTIME, &until);
        until.tv_nsec += 200000000;
        if (until.tv_nsec >= 1000000000) { until.tv_nsec -= 1000000000; until.tv_sec++; }
        bool news = !sem_timedwait(&sShared->done, &until);
        for (int i = 1; i < kSlots; i++) {      // one that hangs or was killed
            Slot& s = sShared->slots[i];
            if (s.status != kRunning || Now() - s.since < kStuckSeconds) continue;
            printf("search: a try did not end within %d s (move %c)\n", kStuckSeconds, s.move.kind);
            KeepCrash(s, parentOf[i]);
            end(i);
            running--;
        }
        if (news) {
            int slot = sShared->ring[taken++ % 4096];
            Slot& s = sShared->slots[slot];
            running--;
            if (s.status == kReached) { reached = slot; break; }
            if (s.status == kCrashed) { if (s.signal > 0) KeepCrash(s, parentOf[slot]); else printf("search: no new process: %s\n", strerror(-s.signal)); end(slot); }
            else if (s.status == kDropped) end(slot);
            else {
                const Node& from = sNodes[parentOf[slot]];
                Node node = { parentOf[slot], slot, 0, from.length + s.length, Away(s.view, s.foes, s.retrace), s.view, std::vector<Keys>(s.keys, s.keys + s.keyCount), s.move, s.foes, s.retrace };
                auto cell = cells.find(CellOf(node.view, node.foes, node.retrace));
                bool keep = node.length <= options.most;
                if (keep && cell != cells.end()) {
                    const Node& old = sNodes[cell->second];
                    keep = old.slot < 0 ? old.tries < 3 || node.length < old.length * 0.8f : old.tries > 25 || node.length < old.length * 0.7f || node.view.health > old.view.health + 0.2f;
                    if (keep && old.slot > 0) { end(old.slot); living.erase(std::find(living.begin(), living.end(), cell->second)); sNodes[cell->second].slot = -1; }
                }
                if (!keep) end(slot);
                else {
                    int n = (int)sNodes.size();
                    sNodes.push_back(node);
                    cells[CellOf(node.view, node.foes, node.retrace)] = n;
                    living.push_back(n);
                    if (node.away < sNodes[closest].away && (node.view.ground || node.view.mode != AVATAR_MODE_ROAM)) closest = n;
                }
            }
        }
        if (Now() - said > 10) {
            said = Now();
            printf("search: %.0f s, %d tries, %lld retraces, %zu places, nearest %.1f: %s\n", said - start, tries, (long long)sShared->played, cells.size(), sNodes[closest].away, Player__Text(sNodes[closest].view).c_str());
            if (!options.beat.empty()) printf("search: the enemies have %.2f of %.2f left\n", sNodes[closest].foes.health, sFoesAtFirst);
        }
    }
    if (reached >= 0) way = WayTo(parentOf[reached], &sShared->slots[reached]);
    else {
        printf("search: nothing in %.0f s, %d tries, %zu places. The nearest was %s\n", Now() - start, tries, cells.size(), Player__Text(sNodes[closest].view).c_str());
        if (sOptions.hasTarget) way = WayTo(closest, 0);
        if (options.partial > 0.0f && sNodes[0].away - sNodes[closest].away >= options.partial) reached = 0;
    }
    for (int i = 0; i < kSlots; i++) end(i);
    int length = 0;
    for (const Keys& k : way) length += k.count;
    if (reached >= 0) printf("search: found after %.1f s, %d tries, %zu places: %d retraces\n", Now() - start, tries, cells.size(), length);
    return reached >= 0;
}
