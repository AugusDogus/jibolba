// AX, the 64 voices of the console's sound library. Written for this port, after the behaviour of the console's; it has what the game uses: ADPCM
// samples, two channels, linear interpolation and the auxiliary bus A.
// The console has two copies of a voice: the game's calls change one, the sound processor plays the other, and at each tick they are matched. So a
// change is heard from the next tick on, and the game sees where a voice was at the start of the tick.
// The console takes voices away when its sound processor has too much to do. The game does not come near: 44 levels with input at random needed 56 % of
// the time at most, with 28 voices.
#include "ax.h"
#include "ax_mixer.h"
#include "vi.h"
#include "game/functions.h"
#include "game/sound.h"
#include <stdio.h>
#include <stdlib.h>

bool gSoundAsReference;

void Sound__Stop(const char* why)
{
    fprintf(stderr, "Sound, retrace %lld: %s The game stops.\n", gRetraces, why);
    abort();
}

namespace {
enum { kPriorities = 32 };              // 0: the free voices
enum Change { kNewState = 1, kNewType = 2, kNewPlace = 4, kNewDecoder = 8, kNewLoop = 16, kNewSource = 32, kNewRatio = 64, kNewVolumes = 128 };

struct Slot {
    _AXVPB shown;                       // what the game holds and reads; the first member, so that the pointers are equal
    void (*onLost)(_AXVPB*);
    int priority;
    Slot *next, *previous;              // of the same priority, the last one taken first
    MixerVoice wanted, real;            // set by the game's calls, and played
    unsigned changes;                   // parts of `wanted` that `real` does not have yet
    bool cut;                           // its sound breaks off: it was stopped or given away
};
struct Queue { Slot *head, *tail; };

Slot sVoices[kVoiceCount];
Queue sQueues[kPriorities];
void (*sTickCallback)();
void (*sAuxCallback)(void* buffers, ReverbEffect* reverb);
ReverbEffect* sAuxReverb;

struct Mixed {
    S16 pairs[kTickPairs][2];           // in the last tick
    // The console mixes, works on the auxiliary bus and hears the result at the same time, so there are three buffers in turn. The voices write to
    // aux[turn], from the next one comes what is heard, and the one behind that is the callback's.
    AuxBuffers aux[3];
    int turn;
    bool auxOn;
    int fades[kBusCount];               // what is left of voices that broke off
} sMixed;

Slot* Of(_AXVPB* voice) { return (Slot*)voice; }
U32 Word(U16 high, U16 low) { return (U32)high << 16 | low; }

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

void Show(Slot* v)
{
    v->shown.state = v->wanted.running ? kAxVoiceRun : kAxVoiceStop;
    v->shown.addr.curHi = v->wanted.place.current >> 16;
    v->shown.addr.curLo = v->wanted.place.current;
}
void Reset(Slot* v)
{
    v->cut = true;
    v->wanted.running = false;
    v->changes = kNewState;             // what the last owner has set and nobody has heard yet is forgotten
    Show(v);
}

void TakeChanges(MixerVoice& real, const MixerVoice& game, unsigned changes)
{
    if (changes & kNewState) real.running = game.running;
    if (changes & kNewPlace) real.place = game.place;
    if (changes & kNewType) real.streamed = game.streamed;
    if (changes & kNewDecoder) real.decoder = game.decoder;
    if (changes & kNewLoop) real.atLoop = game.atLoop;
    // The console copies the ratio alone if both are new. A new sound then begins with the last two samples of the one that had the voice before.
    if (changes & kNewRatio) real.source.ratio = game.source.ratio;
    else if (changes & kNewSource) real.source = game.source;
    if (changes & kNewVolumes) real.volumes = game.volumes;
}
void Exchange(Slot* v)
{
    TakeChanges(v->real, v->wanted, v->changes);
    if (!(v->changes & kNewState)) v->wanted.running = v->real.running;
    if (!(v->changes & kNewPlace)) v->wanted.place.current = v->real.place.current;
    v->changes = 0;
    Show(v);
}

// A voice that breaks off leaves a step in the sound, which is a click. The console lets its last value fall to 0 by at most 20 for each sample.
void CollectCut(MixerVoice& real, bool cut, Mixed& m)
{
    if (!cut && real.running) return;
    for (int b = 0; b < kBusCount; b++) {
        m.fades[b] += real.last[b];
        real.last[b] = 0;
    }
}
void AddFade(int& rest, int* bus)
{
    int step = rest / kTickPairs;
    step = step < -20 ? -20 : step > 20 ? 20 : step ? step : rest < 0 ? -1 : 1;
    for (int i = 0; i < kTickPairs && rest; i++, rest -= step) bus[i] += rest;
}

S16 Saturate(int value) { return value < -32768 ? -32768 : value > 32767 ? 32767 : value; }

MixerVoice& VoiceOf(Slot& v) { return v.real; }
MixerVoice& VoiceOf(MixerVoice& v) { return v; }
template <class Voice> void Mix(Mixed& m, Voice (&voices)[kVoiceCount])
{
    BusSamples buses = {};
    for (int b = 0; b < kBusCount; b++) {
        if (gSoundAsReference) m.fades[b] = 0;
        AddFade(m.fades[b], buses[b]);
    }
    for (Voice& v : voices) if (VoiceOf(v).running) Mixer__AddVoice(VoiceOf(v), buses);
    if (m.auxOn) {
        AuxBuffers &in = m.aux[m.turn], &out = m.aux[(m.turn + 1) % 3];
        memcpy(in.left, buses[kBusReverbLeft], sizeof in.left);
        memcpy(in.right, buses[kBusReverbRight], sizeof in.right);
        for (int i = 0; i < kTickPairs; i++) {
            buses[kBusLeft][i] += out.left[i];
            buses[kBusRight][i] += out.right[i];
        }
    }
    for (int i = 0; i < kTickPairs; i++) {
        m.pairs[i][0] = Saturate(buses[kBusLeft][i]);
        m.pairs[i][1] = Saturate(buses[kBusRight][i]);
    }
}
void Hear(const Mixed& m, S32 (*mix)[2]) { for (int i = 0; i < kTickPairs; i++) for (int side = 0; side < 2; side++) mix[i][side] += m.pairs[i][side]; }

// What the last tick has mixed is heard in this one.
void Tick(S32 (*mix)[2])
{
    Hear(sMixed, mix);
    for (int i = kPriorities - 1; i > 0; i--) for (Slot* v = sQueues[i].head; v; v = v->next) Exchange(v);
    for (Slot* v = sQueues[0].head; v; v = v->next) v->real.running = false;
    for (Slot& v : sVoices) {
        CollectCut(v.real, v.cut, sMixed);
        v.cut = false;
    }
    Mix(sMixed, sVoices);
    if (sAuxCallback) sAuxCallback(&sMixed.aux[(sMixed.turn + 2) % 3], sAuxReverb);
    sMixed.turn = (sMixed.turn + 1) % 3;
    if (sTickCallback) sTickCallback();
    sMixed.auxOn = sAuxCallback != 0;
}

// ---- A copy that goes on without the game (sound_ahead.h) ----
struct Copy {
    MixerVoice voices[kVoiceCount];     // with the changes of the game that they would get in the next tick
    Mixed mixed;
    AxReverb* reverb;
    bool hasReverb, isNew;
} sKept, sCopy;

void Keep()
{
    sKept.mixed = sMixed;
    for (int i = 0; i < kVoiceCount; i++) {
        const Slot& v = sVoices[i];
        MixerVoice& copy = sKept.voices[i] = v.real;
        if (v.priority) TakeChanges(copy, v.wanted, v.changes); else copy.running = false;
        CollectCut(copy, v.cut, sKept.mixed);
    }
    sKept.hasReverb = sMixed.auxOn && sAuxReverb && !sAuxReverb->tempDisable;
    if (sKept.hasReverb) Reverb__Copy(sKept.reverb);
}
void Begin()
{
    AxReverb* reverb = sCopy.reverb;
    sCopy = sKept;
    sCopy.reverb = reverb;
    sCopy.isNew = true;
    if (sCopy.hasReverb) Reverb__Copy(reverb, sKept.reverb);
}
void AddCopy(S32 (*mix)[2])
{
    Copy& c = sCopy;
    Hear(c.mixed, mix);
    if (!c.isNew) for (MixerVoice& v : c.voices) CollectCut(v, false, c.mixed);
    Mix(c.mixed, c.voices);
    if (c.hasReverb) Reverb__Work(c.reverb, c.mixed.aux[(c.mixed.turn + 2) % 3]);
    c.mixed.turn = (c.mixed.turn + 1) % 3;
    if (!c.isNew) return;
    c.isNew = false;                    // a new volume is reached within one tick, and then it stands (mix.cpp)
    for (MixerVoice& v : c.voices) {
        v.volumes.voice.step = 0;
        for (Ramp& bus : v.volumes.buses) bus.step = 0;
    }
}
}

int Voice__Index(const _AXVPB* voice) { return (const Slot*)voice - sVoices; }
void Voice__SetVolumes(_AXVPB* voice, const VoiceVolumes& volumes)
{
    Of(voice)->wanted.volumes = volumes;
    Of(voice)->changes |= kNewVolumes;
}

extern "C" {
void AXInit()
{
    static bool started;
    if (started) Sound__Stop("AXInit is called a second time.");
    started = true;
    for (Slot& v : sVoices) {
        Reset(&v);
        PutFirst(&v, 0);
    }
    sKept.reverb = Reverb__New();
    sCopy.reverb = Reverb__New();
    Ai__AddSource(Tick, { Keep, Begin, AddCopy });
}
void AXSetCompressor(int on) { if (on) Sound__Stop("AXSetCompressor(1): this port has no compressor."); }
void AXRegisterCallback(void (*callback)()) { sTickCallback = callback; }
void AXRegisterAuxACallback(void (*callback)(void* buffers, ReverbEffect* reverb), ReverbEffect* reverb)
{
    sAuxCallback = callback;
    sAuxReverb = reverb;
}

_AXVPB* AXAcquireVoice(int priority, void (*onLost)(_AXVPB* voice), void* userContext)
{
    Slot* v = sQueues[0].head;
    // None is free: the oldest one of the lowest priority below this one.
    for (int i = 1; !v && i < priority; i++) {
        v = sQueues[i].tail;
        if (v && v->onLost) v->onLost(&v->shown);       // it may give the voice back
    }
    if (!v) return 0;
    Remove(v);
    PutFirst(v, priority);
    Reset(v);
    v->onLost = onLost;
    v->shown.userContext = userContext;
    return &v->shown;
}
void AXFreeVoice(_AXVPB* voice)
{
    Slot* v = Of(voice);
    if (v->priority == 0) Sound__Stop("AXFreeVoice: this voice is free already.");
    Remove(v);
    PutFirst(v, 0);
    Reset(v);
}
void AXSetVoicePriority(_AXVPB* voice, int priority)
{
    Remove(Of(voice));
    PutFirst(Of(voice), priority);
}

void AXSetVoiceState(_AXVPB* voice, int state)
{
    Slot* v = Of(voice);
    v->wanted.running = state == kAxVoiceRun;
    v->changes |= kNewState;
    if (!v->wanted.running) v->cut = true;
    Show(v);
}
void AXSetVoiceType(_AXVPB* voice, int type)
{
    Of(voice)->wanted.streamed = type == 1;
    Of(voice)->changes |= kNewType;
}
int AXSetVoiceSrcType(_AXVPB*, int type)
{
    if (type != 1) Sound__Stop("AXSetVoiceSrcType: only linear interpolation (1) is there.");
    return 0;
}
void AXSetVoiceAddr(_AXVPB* voice, AxVoiceAddr* addr)
{
    if (addr->format != 0) Sound__Stop("AXSetVoiceAddr: only ADPCM (format 0) is there.");
    Slot* v = Of(voice);
    v->shown.addr = *addr;
    VoicePlace& p = v->wanted.place;
    p.loops = addr->loop != 0;
    p.loop = Word(addr->loopHi, addr->loopLo);
    p.end = Word(addr->endHi, addr->endLo);
    p.current = Word(addr->curHi, addr->curLo);
    v->changes |= kNewPlace | kNewDecoder;
    Show(v);
}
void AXSetVoiceAdpcm(_AXVPB* voice, AxVoiceAdpcm* adpcm)
{
    VoiceDecoder& d = Of(voice)->wanted.decoder;
    static_assert(sizeof adpcm->coefs == sizeof d.coefs, "eight pairs of coefficients");
    memcpy(d.coefs, &adpcm->coefs, sizeof d.coefs);
    d.state = { adpcm->predScale, (S16)adpcm->yn1, (S16)adpcm->yn2 };
    Of(voice)->changes |= kNewDecoder;
}
void AXSetVoiceAdpcmLoop(_AXVPB* voice, AxVoiceAdpcmLoop* loop)
{
    Of(voice)->wanted.atLoop = { loop->predScale, (S16)loop->yn1, (S16)loop->yn2 };
    Of(voice)->changes |= kNewLoop;
}
void AXSetVoiceSrc(_AXVPB* voice, AxVoiceSrc* src)
{
    Slot* v = Of(voice);
    v->wanted.source = { Word(src->ratioHi, src->ratioLo), src->currentAddressFrac, (S16)src->lastSamples[2], (S16)src->lastSamples[3] };
    v->changes = (v->changes | kNewSource) & ~kNewRatio;
}
int AXSetVoiceSrcRatio(_AXVPB* voice, float ratio)
{
    const U32 r = ToU32(65536.0f * ratio);
    Of(voice)->wanted.source.ratio = r > 0x40000 ? 0x40000 : r;
    Of(voice)->changes |= kNewRatio;
    return 0;
}
}
