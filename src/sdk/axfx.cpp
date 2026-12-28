// AXFX, the reverb. Written for this port, after the arithmetic of the console's: a delay, two comb filters side by side, an all-pass filter, a low-pass
// filter and a second all-pass filter for each channel.
// Its memory is its own and not the game's heap, so that no address of the game hangs on the sound.
#include "ax.h"
#include "clib/game_libc.h"
#include "game/functions.h"
#include "game/sound.h"

namespace {
enum { kCombs = 2, kLongestDelay = 1999, kLongestPreDelay = kPairsPerSecond / 10 };
const int kCombDelays[kCombs] = { 1789, 1999 }, kPassDelays[2] = { 433, 149 };

struct DelayLine {
    float samples[kLongestDelay + 2];
    int length, in;             // the output is two behind the input, in a ring of `delay + 2`
    float last;
    void Start(int delay) { length = delay + 2; }
    void Push(float sample)
    {
        samples[in] = sample;
        last = samples[(in + 2) % length];
        if (++in == length) in = 0;
    }
};
struct ReverbChannel {
    DelayLine combs[kCombs], passes[2];
    float preDelay[kLongestPreDelay];
    int preDelayAt;
    float lowPass;
};
}
struct AxReverb {
    ReverbChannel channels[2];
    float combGains[kCombs], passGain, lowPassGain, wet, dry;
    int preDelay;               // samples, 0: none
};
namespace {
AxReverb sReverb;                 // the game has one at a time

float Pass(DelayLine& line, float gain, float sample)
{
    const float before = line.last;
    const float in = gain * before + sample;
    line.Push(in);
    return before - gain * in;
}

int Step(const AxReverb& r, ReverbChannel& c, int input)
{
    const float now = (float)input;
    float x = now;
    if (r.preDelay) {
        x = c.preDelay[c.preDelayAt];
        c.preDelay[c.preDelayAt] = now;
        if (++c.preDelayAt >= r.preDelay - 1) c.preDelayAt = 0;
    }
    for (int i = 0; i < kCombs; i++) c.combs[i].Push(r.combGains[i] * c.combs[i].last + x);
    x = Pass(c.passes[0], r.passGain, c.combs[0].last + c.combs[1].last);
    c.lowPass = r.lowPassGain * c.lowPass + x * 0.3f;
    x = Pass(c.passes[1], r.passGain, c.lowPass);
    return ToS32(r.wet * x + r.dry * now);
}
}

AxReverb* Reverb__New() { return new AxReverb(); }
void Reverb__Copy(AxReverb* to, const AxReverb* from) { *to = from ? *from : sReverb; }
void Reverb__Work(AxReverb* reverb, AuxBuffers& b)
{
    for (int i = 0; i < kTickPairs; i++) {
        b.left[i] = Step(*reverb, reverb->channels[0], b.left[i]);
        b.right[i] = Step(*reverb, reverb->channels[1], b.right[i]);
    }
}

extern "C" {
void AXFXSetHooks(void* (*)(int size), int (*)(void* block)) {}     // memory for the reverb

void AXFXReverbStdInit(ReverbEffect* reverb)
{
    const ReverbSettings& s = reverb->settings;
    if (!(s.coloration >= 0 && s.coloration <= 1 && s.mix >= 0 && s.mix <= 1 && s.time >= 0.01f && s.time <= 10 && s.damping >= 0 && s.damping <= 1
        && s.preDelay >= 0 && s.preDelay <= 0.1f)) Sound__Stop("AXFXReverbStdInit: a setting of the reverb is out of its range.");
    AxReverb& r = sReverb;
    memset(&r, 0, sizeof r);
    for (ReverbChannel& c : r.channels) {
        for (int i = 0; i < kCombs; i++) c.combs[i].Start(kCombDelays[i]);
        for (int i = 0; i < 2; i++) c.passes[i].Start(kPassDelays[i]);
    }
    for (int i = 0; i < kCombs; i++) r.combGains[i] = Game__Powf(10.0f, (float)(kCombDelays[i] * -3) / (32000.0f * s.time));
    r.passGain = s.coloration;
    r.lowPassGain = 1.0f - (0.05f + 0.8f * (s.damping < 0.05f ? 0.05f : s.damping));
    r.wet = s.mix * 0.6f;
    r.dry = 0.6f - r.wet;
    r.preDelay = ToS32(32000.0f * s.preDelay);
}
void AXFXReverbStdShutdown(ReverbEffect*) {}

void AXFXReverbStdCallback(void* buffers, ReverbEffect* reverb)
{
    if (!reverb->tempDisable) Reverb__Work(&sReverb, *(AuxBuffers*)buffers);
}
}
