// The 64 voices of the console's sound library without any sound, for comparisons with the reference until the port has its own mixer (package C14).
// The game asks a voice whether it still plays and how far it is, and its scripts wait for that. So time has to pass here as it does there:
// one step of 5 ms, 160 samples, for each sound tick of rule 6 in reference/README.md.
// All functions are weak: as soon as src/sdk has real ones, those are used and nothing here runs.
#include "game/functions.h"
#include "game/sound.h"
#include "sdk/vi.h"
#include "silent_voices.h"

long long gSilentTicks;

namespace {
enum { kVoices = 64, kPriorities = 32, kSamples = 160, kAramNibbles = 0x2000000 };
// Where a voice is. Of these the game has one copy, which its calls change, and the sound processor another one, which moves on.
struct Place {
    bool running;
    bool loops;
    int format;                         // 0: ADPCM, the addresses count nibbles, and a frame of 16 begins with 2 that are no samples
    U32 current, end, loop;
    U32 ratio, fraction;                // 16.16
};
struct Slot {
    _AXVPB shown;                       // what the game holds; the first member, so that the pointers are equal
    void (*onLost)(_AXVPB*);
    int priority;                       // 0: free
    Slot *next, *previous;             // among those of the same priority, the last one taken comes first
    Place wanted, real;
    bool newState, newAddress, newSource, newRatio;
};
struct Queue { Slot *head, *tail; };
Slot sVoices[kVoices];
Queue sQueues[kPriorities];
void (*sFrameCallback)();
bool sStarted;

void Remove(Slot* v)
{
    Queue& q = sQueues[v->priority];
    (v->previous ? v->previous->next : q.head) = v->next;
    (v->next ? v->next->previous : q.tail) = v->previous;
}
void PutFirst(Slot* v, int priority)
{
    Queue& q = sQueues[priority];
    v->priority = priority;
    v->previous = 0;
    v->next = q.head;
    (q.head ? q.head->previous : q.tail) = v;
    q.head = v;
}
void Reset(Slot* v)
{
    v->wanted.running = false;
    v->shown.state = kAxVoiceStop;
    v->newState = true;
}
void Show(Slot* v)
{
    v->shown.state = v->wanted.running ? kAxVoiceRun : kAxVoiceStop;
    v->shown.addr.curHi = v->wanted.current >> 16;
    v->shown.addr.curLo = v->wanted.current;
}

void Exchange(Slot* v)
{
    if (v->newState) v->real.running = v->wanted.running; else v->wanted.running = v->real.running;
    if (v->newAddress) {
        v->real.loops = v->wanted.loops;
        v->real.format = v->wanted.format;
        v->real.end = v->wanted.end;
        v->real.loop = v->wanted.loop;
        v->real.current = v->wanted.current;
    } else v->wanted.current = v->real.current;
    if (v->newRatio) v->real.ratio = v->wanted.ratio;
    else if (v->newSource) { v->real.ratio = v->wanted.ratio; v->real.fraction = v->wanted.fraction; }
    v->newState = v->newAddress = v->newSource = v->newRatio = false;
    Show(v);
}
void Advance(Place& p)
{
    if (!p.running) return;
    const U32 last = p.format == 0 ? kAramNibbles : p.format == 10 ? kAramNibbles / 4 : kAramNibbles / 2;
    unsigned long long way = p.fraction + (unsigned long long)(p.ratio ? p.ratio : 0x10000) * kSamples;
    p.fraction = way & 0xFFFF;
    for (way >>= 16; way && p.running; way--) {
        if (p.format == 0 && (p.current & 15) < 2) p.current = (p.current & ~15u) + 2;
        if (p.current >= last) p.running = false;
        else if (p.current != p.end) p.current++;
        else if (p.loops) p.current = p.loop;
        else p.running = false;
    }
}

void Tick()
{
    for (int i = kPriorities - 1; i > 0; i--) for (Slot* v = sQueues[i].head; v; v = v->next) Exchange(v);
    for (Slot* v = sQueues[0].head; v; v = v->next) v->real.running = false;
    for (Slot& v : sVoices) Advance(v.real);
    if (sFrameCallback) sFrameCallback();
}
void Retrace()
{
    static double due;
    due += 16.6833 / 5;
    for (; due >= 1; due -= 1) {
        if (!sStarted) continue;
        gSilentTicks++;
        Tick();
    }
}
U32 Word(U16 high, U16 low) { return (U32)high << 16 | low; }
}

void SilentVoices__Start() { Retrace__On(kRetraceSound, Retrace); }

extern "C" {
#define WEAK __attribute__((weak))
WEAK void AXInit()
{
    sStarted = true;
    for (Slot& v : sVoices) { Reset(&v); PutFirst(&v, 0); }
}
WEAK void AXRegisterCallback(void (*callback)()) { sFrameCallback = callback; }
WEAK _AXVPB* AXAcquireVoice(int priority, void (*onLost)(_AXVPB* voice), void* userContext)
{
    Slot* v = sQueues[0].head;
    if (v) Remove(v);
    // None is free: the oldest one of the lowest priority below this one.
    for (int i = 1; !v && i < priority; i++) {
        v = sQueues[i].tail;
        if (!v) continue;
        // The owner may give it back in its callback, so it is in no queue for the moment but may be put into the free one.
        if (v->onLost) v->onLost(&v->shown);
        Remove(v);
    }
    if (!v) return 0;
    PutFirst(v, priority);
    v->onLost = onLost;
    v->shown.userContext = userContext;
    Reset(v);
    return &v->shown;
}
WEAK void AXFreeVoice(_AXVPB* voice)
{
    Slot* v = (Slot*)voice;
    Remove(v);
    Reset(v);
    PutFirst(v, 0);
}
WEAK void AXSetVoicePriority(_AXVPB* voice, int priority)
{
    Slot* v = (Slot*)voice;
    Remove(v);
    PutFirst(v, priority);
}
WEAK void AXSetVoiceState(_AXVPB* voice, int state)
{
    Slot* v = (Slot*)voice;
    v->wanted.running = state == kAxVoiceRun;
    v->shown.state = state;
    v->newState = true;
}
WEAK void AXSetVoiceAddr(_AXVPB* voice, AxVoiceAddr* addr)
{
    Slot* v = (Slot*)voice;
    Place& p = v->wanted;
    p.loops = addr->loop != 0;
    p.format = addr->format;
    p.loop = Word(addr->loopHi, addr->loopLo);
    p.end = Word(addr->endHi, addr->endLo);
    p.current = Word(addr->curHi, addr->curLo);
    v->newAddress = true;
    Show(v);
}
WEAK void AXSetVoiceSrc(_AXVPB* voice, AxVoiceSrc* src)
{
    Slot* v = (Slot*)voice;
    v->wanted.ratio = Word(src->ratioHi, src->ratioLo);
    v->wanted.fraction = src->currentAddressFrac;
    v->newSource = true;
    v->newRatio = false;
}
WEAK int AXSetVoiceSrcRatio(_AXVPB* voice, float ratio)
{
    Slot* v = (Slot*)voice;
    U32 r = ToU32(65536.0f * ratio);
    v->wanted.ratio = r > 0x40000 ? 0x40000 : r;
    v->newRatio = true;
    return 0;
}
}
