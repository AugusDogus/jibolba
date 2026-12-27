// See script_log.h. The rules for what is written, and how, are those of runtime/src/reference.h in the reference (reference/reference.patch).
#include "game/functions.h"
#include "game/actor_base.h"
#include "game/avatar.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/random.h"
#include "game/script.h"
#include "game/world.h"
#include "port/arena.h"
#include "libc/rand.h"
#include "sdk/vi.h"
#include "script_log.h"
#include <deque>
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

void (*gScriptLogEvent)(const std::string&, const std::string&);
bool gScriptLogQuiet;

namespace {
struct Call {
    bool open = true;
    long long retrace = 0;
    ts_Actor* ts = 0;
    int thread = 0;
    std::string head, arguments, results;
};
FILE *sScript, *sState, *sEvents;
std::map<U32, std::string>& Names() { static std::map<U32, std::string> names; return names; }     // filled by constructors of the game too
std::deque<Call> sCalls;                            // in the order in which they began; written when all before them have ended
std::map<void*, std::vector<Call*>> sOpen;          // the native functions that each thread of the console is in, the innermost last
std::string sLevel;
bool sFirstUpdate;

FILE* Open(const std::string& path, const char* head)
{
    FILE* f = fopen(path.c_str(), "w");
    if (!f) { fprintf(stderr, "The script log cannot write %s. Is its folder there?\n", path.c_str()); exit(1); }
    fprintf(f, "%s\n", head);
    return f;
}
std::string Format(const char* format, double v) { char b[64]; snprintf(b, sizeof b, format, v); return b; }

std::string Quoted(const char* s, size_t most)
{
    std::string o = "\"";
    for (size_t i = 0; i < most && s[i]; i++) {
        unsigned char c = s[i];
        if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
        else if (c < 0x20 || c >= 0x7F) { char b[8]; snprintf(b, sizeof b, "\\x%02x", c); o += b; }
        else o += (char)c;
    }
    return o + "\"";
}
// Any number may look like an address, so these reads go to memory that is perhaps free: not for the sanitizer.
template <class T> __attribute__((no_sanitize("address", "undefined"))) T* Peek(const void* object, size_t offset) { return *(T* const*)((const char*)object + offset); }
bool InArena(const void* p, size_t size) { return (size_t)p >= (size_t)gArena && (size_t)p - (size_t)gArena <= kArenaSize - size; }
bool IsActor(const void* p)
{
    if (!InArena(p, sizeof(CActor)) || (size_t)p % 8) return false;
    const long long vtable = Peek<const char>(p, 0) - gArena;     // lies in the program, as the arena does
    ts_Actor* ts = Peek<ts_Actor>(p, offsetof(CActor, ts));
    return llabs(vtable) < 0x80000000ll && InArena(ts, sizeof(ts_Actor)) && (size_t)ts % 8 == 0 && Peek<void>(ts, offsetof(ts_Actor, actorInfo) + offsetof(InstanceInfo, actor)) == p;
}
std::string InstanceName(ts_Actor* ts)
{
    std::string s = Quoted(ts->actorInfo.name, sizeof ts->actorInfo.name);
    CActor* actor = ts->actorInfo.actor;
    if (InArena(actor, sizeof(CActor)) && actor->ts == ts) s += "#" + std::to_string(actor->serial);
    return s;
}
std::string Value(U32 cell, int type)
{
    if (type == TS_FLOAT) { float f; memcpy(&f, &cell, 4); return Format("%.9gf", f); }
    if (type >= TS_STRING && type <= TS_HEAP_STRING) return cell < kCellHeap ? "null-string" : Quoted((const char*)ScriptCell__Pointer(cell), 400);
    if (cell < kCellHeap + 0x3100) return std::to_string((int)cell);        // the console has nothing below that
    if (cell >= kCellOutside && cell < kCellOutside + 0x1000000u) return "static:?";
    void* p = ScriptCell__Pointer(cell);
    if (IsActor(p)) return "actor:" + InstanceName(((CActor*)p)->ts);
    if (InArena(p, sizeof(ts_Actor)) && (size_t)p % 8 == 0) {
        void* actor = Peek<void>(p, offsetof(ts_Actor, actorInfo) + offsetof(InstanceInfo, actor));
        if (IsActor(actor) && ((CActor*)actor)->ts == p) return "instance:" + InstanceName((ts_Actor*)p);
    }
    // An object without a name, or a number that looks like one: the reference cannot tell either. The game uses 27 MB of the arena,
    // and all of it with the sanitizers, where freed memory is not used again.
    return cell < (__has_feature(address_sanitizer) ? kCellHeap + kArenaSize : 0x84000000u) ? "address" : std::to_string((int)cell);
}
void* Thread() { return OSGetCurrentThread(); }
Call* Running(ts_Actor* ts, int thread)
{
    auto it = sOpen.find(Thread());
    if (it == sOpen.end() || it->second.empty()) return 0;
    Call* c = it->second.back();
    return c->ts == ts && c->thread == thread ? c : 0;
}
void Add(std::string& to, const std::string& s) { if (!to.empty()) to += ", "; to += s; }
void WriteEnded()
{
    for (; !sCalls.empty() && !sCalls.front().open; sCalls.pop_front()) {
        const Call& c = sCalls.front();
        if (c.ts) fprintf(sScript, "%lld\t%s\t%s\t%s\n", c.retrace, c.head.c_str(), c.arguments.c_str(), c.results.c_str());
        else fprintf(sScript, "%lld\t%s\n", c.retrace, c.head.c_str());
    }
}
}

void ScriptLog__Start(const std::string& directory)
{
    sScript = Open(directory + "/script.tsv", "retrace\tactor\tthread\tnative\targuments\tresults");
    sState = Open(directory + "/state.tsv", "retrace\tframe\tnow\tms\tgRandom\tparticleRandom\tswooshRandom\trand\tlevel\tx\ty\tz\tticks");
    sEvents = Open(directory + "/events.tsv", "retrace\tevent\targument");
}
void ScriptLog__Stop()
{
    if (!sScript) return;
    for (Call& c : sCalls) c.open = false;
    WriteEnded();
    fclose(sScript); fclose(sState); fclose(sEvents);
    sScript = 0;
}
void ScriptLog__Retrace()
{
    if (!sScript) return;
    fprintf(sState, "%lld\t%d\t%u\t%u\t%08X\t%08X\t%08X\t%08X\t%d", gRetraces, gTime.frame, gTime.now, gTime.ms, gRandom.seed, *ScriptLog__ParticleSeed(), *ScriptLog__SwooshSeed(), gRandNext, gGame ? gGame->setup.level : -1);
    CActor* tak = gWorld ? gWorld->players[0] : 0;
    if (tak) fprintf(sState, "\t%.9g\t%.9g\t%.9g", tak->pos.x, tak->pos.y, tak->pos.z); else fprintf(sState, "\t-\t-\t-");
    fprintf(sState, "\t-\n");       // the sound ticks are not counted here
    for (FILE* f : { sScript, sState, sEvents }) fflush(f);         // what was written is there after a crash
}

void ScriptLog__Register(const char* name) { Names()[Hash__Buffer32(name, strlen(name), 0)] = name; }
void ScriptLog__Begin(ts_Actor* ts, int thread, int import, bool exists)
{
    if (!sScript) return;
    U32 hash = ts->threads[thread]->script->imports[import].nameHash;
    auto name = Names().find(hash);
    char unknown[16];
    snprintf(unknown, sizeof unknown, "?%08X", hash);
    sCalls.emplace_back();
    Call& c = sCalls.back();
    c.retrace = gRetraces;
    c.ts = ts;
    c.thread = thread;
    c.head = InstanceName(ts) + "\t" + std::to_string(thread) + "\t" + (name == Names().end() ? unknown : name->second) + (exists ? "" : " (missing)");
    sOpen[Thread()].push_back(&c);
}
void ScriptLog__End()
{
    if (!sScript) return;
    std::vector<Call*>& open = sOpen[Thread()];
    if (open.empty()) return;           // it began before the log
    open.back()->open = false;
    open.pop_back();
    WriteEnded();
}
void ScriptLog__Pop(ts_Actor* ts, int thread)
{
    if (!sScript) return;
    Call* c = Running(ts, thread);
    if (!c) return;
    ts_Thread* t = ts->threads[thread];
    if (t->sp < 0) { Add(c->arguments, "empty"); return; }
    U32 cell;
    memcpy(&cell, &t->stack[t->sp], 4);
    Add(c->arguments, Value(cell, t->stackTypes[t->sp]));
}
void ScriptLog__PushInt(ts_Actor* ts, int thread, int value)
{
    if (Call* c = sScript ? Running(ts, thread) : 0) Add(c->results, Value(value, TS_INT));
}
void ScriptLog__PushFloat(ts_Actor* ts, int thread, float value)
{
    if (Call* c = sScript ? Running(ts, thread) : 0) Add(c->results, Format("%.9gf", value));
}
void ScriptLog__Event(const char* what, const char* argument)
{
    if (!sScript || gScriptLogQuiet) return;
    fprintf(sEvents, "%lld\t%s\t%s\n", gRetraces, what, argument);
    sCalls.emplace_back();
    Call& c = sCalls.back();
    c.open = false;
    c.retrace = gRetraces;
    c.head = std::string("#\t") + what + "\t" + argument;
    WriteEnded();
    if (gScriptLogEvent) gScriptLogEvent(what, argument);
}
void ScriptLog__EventNumber(const char* what, int argument) { ScriptLog__Event(what, std::to_string(argument).c_str()); }
void ScriptLog__Open(const char* level) { sLevel = level; ScriptLog__Event("open", level); }
void ScriptLog__Archive() { ScriptLog__Event("archive", sLevel.c_str()); }
void ScriptLog__Loaded() { sFirstUpdate = true; ScriptLog__Event("loaded", sLevel.c_str()); }
void ScriptLog__Update() { if (sFirstUpdate) { sFirstUpdate = false; ScriptLog__Event("update", sLevel.c_str()); } }
