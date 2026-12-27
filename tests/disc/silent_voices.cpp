// Voices that run through their samples without a sound, in place of the stubs of AX. The streams of speech (AxStream) read the disc and fill the auxiliary
// memory as fast as their voice plays; without voices they do not go past the first read. For tests until the port has its own AX library.
#include "game/functions.h"
#include "game/sound.h"
#include "sdk/dvd_callbacks.h"
#include "sdk/vi.h"

namespace {
struct SilentVoice {
    _AXVPB pb;                  // the game reads its context, state and position
    bool used;
    int priority;
    void (*onLost)(_AXVPB*);
    U32 position, loop, end;    // in nibbles, 16 to a frame, the first two are its head
    bool loops;
    U32 ratio, fraction;        // source samples for each of the 32,000 a second, 16.16
};
SilentVoice sVoices[64];
void (*sFrame)();
double sTicks;

SilentVoice* Of(_AXVPB* pb) { return (SilentVoice*)pb; }
U32 Word(U16 high, U16 low) { return (U32)high << 16 | low; }
void Publish(SilentVoice& v)
{
    v.pb.addr.curHi = v.position >> 16;
    v.pb.addr.curLo = v.position;
}

void Play(SilentVoice& v)
{
    v.fraction += 160 * v.ratio;
    U32 samples = v.fraction >> 16;
    v.fraction &= 0xFFFF;
    for (; samples && v.pb.state == kAxVoiceRun; samples--) {
        if (v.position >= v.end) {
            v.position = v.loop;
            if (!v.loops) v.pb.state = kAxVoiceStop;
        } else {
            v.position++;
        }
        if ((v.position & 15) == 0) v.position += 2;
    }
    Publish(v);
}

void OnRetrace()        // rule 6 of reference/README.md
{
    sTicks += 16.6833 / 5;
    while (sTicks >= 1) {
        sTicks -= 1;
        for (SilentVoice& v : sVoices) if (v.used) Play(v);
        InterruptScope scope;
        if (sFrame) sFrame();
    }
}
}

extern "C" {
void AXInit() { Retrace__On(kRetraceSound, OnRetrace); }
void AXRegisterCallback(void (*callback)()) { sFrame = callback; }
_AXVPB* AXAcquireVoice(int priority, void (*onLost)(_AXVPB*), void* userContext)
{
    SilentVoice* voice = 0;
    for (SilentVoice& v : sVoices) if (!v.used) { voice = &v; break; }
    if (!voice) {
        for (SilentVoice& v : sVoices) if (v.priority < priority && (!voice || v.priority < voice->priority)) voice = &v;
        if (!voice) return 0;
        if (voice->onLost) voice->onLost(&voice->pb);
    }
    *voice = SilentVoice();
    voice->used = true;
    voice->priority = priority;
    voice->onLost = onLost;
    voice->ratio = 0x10000;
    voice->pb.userContext = userContext;
    return &voice->pb;
}
void AXFreeVoice(_AXVPB* pb) { Of(pb)->used = false; }
void AXSetVoicePriority(_AXVPB* pb, int priority) { Of(pb)->priority = priority; }
void AXSetVoiceState(_AXVPB* pb, int state) { pb->state = state; }
void AXSetVoiceAddr(_AXVPB* pb, AxVoiceAddr* addr)
{
    SilentVoice& v = *Of(pb);
    v.position = Word(addr->curHi, addr->curLo);
    v.loop = Word(addr->loopHi, addr->loopLo);
    v.end = Word(addr->endHi, addr->endLo);
    v.loops = addr->loop != 0;
    Publish(v);
}
void AXSetVoiceSrc(_AXVPB* pb, AxVoiceSrc* src) { Of(pb)->ratio = Word(src->ratioHi, src->ratioLo); }
int AXSetVoiceSrcRatio(_AXVPB* pb, float ratio) { Of(pb)->ratio = (U32)(ratio * 65536); return 1; }
}
