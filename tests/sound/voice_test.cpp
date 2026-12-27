// The voices (src/sdk/ax*.cpp), their volumes (mix.cpp) and the reverb (axfx.cpp) without the game: volumes and pans, the end of a sound, the memory of a
// stream, the fading of a voice that is cut off, and who loses a voice. Exit code 0: all is as it has to be.
// The two sums were recorded when nine tapes and the reverb of a level sounded as the reference in every sample (voices.sh); they are the same on every system.
#include "game/functions.h"
#include "game/sound.h"
#include "sdk/ar.h"
#include "sdk/ax.h"
#include "sdk/vi.h"
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <vector>

namespace {
int sBad;
void Check(bool good, const char* what)
{
    if (!good) sBad++;
    printf("%s %s\n", good ? "good" : "BAD ", what);
}

std::vector<int> sLeft, sRight;
void Listen(const S16 (*pairs)[2], int count)
{
    for (int i = 0; i < count; i++) {
        sLeft.push_back(pairs[i][0]);
        sRight.push_back(pairs[i][1]);
    }
}
void Hear(int retraces)
{
    sLeft.clear();
    sRight.clear();
    while (retraces--) Retrace__Run();
}
int LargestStep(const std::vector<int>& sound)
{
    int step = 0;
    for (size_t i = 1; i < sound.size(); i++) step = std::max(step, abs(sound[i] - sound[i - 1]));
    return step;
}

struct Sum {
    unsigned long long value = 1469598103934665603ull;
    void Add(int x) { for (int i = 0; i < 4; i++) value = (value ^ (x >> 8 * i & 255)) * 1099511628211ull; }
    bool Is(unsigned long long wanted) const
    {
        if (value != wanted) printf("     the sum is 0x%016llx\n", value);
        return value == wanted;
    }
};

enum { kFrame = 8, kLoud = 28672 };     // bytes of 14 samples; 7 << 12
// A sound from `aram` on, at the rate of the output. Without coefficients each nibble is a sample of its own.
_AXVPB* Voice(int aram, int frames, bool loops, int input, int pan, int priority = 1, void (*onLost)(_AXVPB*) = 0)
{
    _AXVPB* voice = AXAcquireVoice(priority, onLost, 0);
    if (!voice) return 0;
    const U32 start = aram * 2 + 2, end = (aram + frames * kFrame) * 2 - 1;
    AxVoiceAddr place = { loops, 0, (U16)(start >> 16), (U16)start, (U16)(end >> 16), (U16)end, (U16)(start >> 16), (U16)start };
    AxVoiceSrc source = { 1 };
    AxVoiceAdpcm decoder = {};
    AxVoiceAdpcmLoop atLoop = { gAram[aram] };
    decoder.predScale = gAram[aram];
    MIXInitChannel(voice, 1, input, -904, -904, pan, 127, 0);
    AXSetVoiceType(voice, 0);
    AXSetVoiceAddr(voice, &place);
    AXSetVoiceSrcType(voice, 1);
    AXSetVoiceSrc(voice, &source);
    AXSetVoiceAdpcm(voice, &decoder);
    AXSetVoiceAdpcmLoop(voice, &atLoop);
    AXSetVoiceState(voice, kAxVoiceRun);
    return voice;
}
void Free(_AXVPB* voice)
{
    MIXReleaseChannel(voice);
    AXFreeVoice(voice);
    Hear(4);
}
enum { kSteady = 0x1000, kStill = 0x2000 };     // places in the auxiliary memory: a constant loud sound, and nibbles of 0
void MakeSounds()
{
    for (int i = 0; i < 0x1000; i++) {
        gAram[kSteady + i] = i % kFrame ? 0x77 : 12;
        gAram[kStill + i] = 0;
    }
}

int Scaled(int sample, int factor) { return sample * factor >> 15; }

void Volumes()
{
    // Factors from the memory of the console's program: -46, pan 64 in the middle, pan 37
    _AXVPB* voice = Voice(kSteady, 4, true, -46, 64);
    Hear(2);
    Check(sLeft.back() == Scaled(Scaled(kLoud, 0x4B5F), 0x5A9D) && sRight.back() == sLeft.back(), "a volume in the middle");
    MIXSetPan(voice, 37);
    MIXSetInput(voice, 0);
    Hear(2);
    Check(sLeft.back() == Scaled(Scaled(kLoud, 0x7FFF), 0x6BB2) && sRight.back() == Scaled(Scaled(kLoud, 0x7FFF), 0x44BD), "a pan to the left");
    Check(LargestStep(sLeft) < 200 && LargestStep(sRight) < 200, "volumes change without a step");

    Sum sum;
    for (int db = -904; db <= 60; db++) {
        MIXInitChannel(voice, 1, db, -904, -904, 0, 127, 0);
        Hear(2);
        sum.Add(sLeft.back());
        sum.Add(sRight.back());
    }
    for (int pan = 0; pan < 128; pan++) {
        MIXInitChannel(voice, 1, 0, -904, -904, pan, 127, 0);
        Hear(2);
        sum.Add(sLeft.back());
        sum.Add(sRight.back());
    }
    Check(sum.Is(0xaf7ad88f7a240d66), "every volume and pan");
    MIXSetSoundMode(0);
    MIXSetPan(voice, 0);
    Hear(2);
    Check(sLeft.back() == sRight.back() && sLeft.back() == Scaled(Scaled(kLoud, 0x7FFF), 0x7FFF), "mono: no pan");
    MIXSetSoundMode(1);
    Free(voice);
}

void End()
{
    _AXVPB* voice = Voice(kSteady, 2, false, 0, 0);
    Check(voice->state == kAxVoiceRun && voice->Position() == kSteady * 2 + 2, "a new sound is at its start");
    Hear(3);
    Check(voice->state == kAxVoiceStop, "a sound that does not loop stops");
    Check(sLeft.size() - std::count(sLeft.begin(), sLeft.end(), 0) == 28, "and has all its 28 samples");
    Free(voice);

    voice = Voice(kSteady, 4, true, 0, 0);
    Hear(30);
    Check(voice->state == kAxVoiceRun && voice->Position() >= kSteady * 2 && voice->Position() < (kSteady + 4 * kFrame) * 2, "one that loops stays in its loop");
    for (int asReference = 1; asReference >= 0; asReference--) {
        gSoundAsReference = asReference;
        AXSetVoiceState(voice, kAxVoiceRun);
        Hear(3);
        AXSetVoiceState(voice, kAxVoiceStop);
        Hear(1);
        const int loud = sLeft.front(), step = LargestStep(sLeft);
        Hear(30);
        if (asReference) Check(step == loud, "a voice that is cut off, as in the reference");
        else Check(loud > 28000 && step == 20 && LargestStep(sLeft) == 20 && sLeft.back() == 0, "a voice that is cut off fades");
    }
    Free(voice);
}

// A sound whose samples do not change by themselves: it keeps what the decoder remembers.
void Streams()
{
    for (int streamed = 0; streamed < 2; streamed++) {
        _AXVPB* voice = Voice(kStill, 100, true, 0, 0);
        AxVoiceAdpcm decoder = {};
        decoder.coefs.a[0][0] = 2048;
        decoder.yn1 = 10000;
        AXSetVoiceAdpcm(voice, &decoder);
        AXSetVoiceType(voice, streamed);
        Hear(2);
        const int before = sLeft.back();
        Hear(6);        // over the end
        if (streamed) Check(before == 9998 && sLeft.back() == before, "a stream keeps its history at the end of its buffer");
        else Check(before == 9998 && sLeft.back() == 0, "a looped sound takes that of its loop");
        Free(voice);
    }
}

_AXVPB* sLost;
int sLosses;
void OnLost(_AXVPB* voice) { sLost = voice; sLosses++; }
void OnLostFree(_AXVPB* voice) { OnLost(voice); MIXReleaseChannel(voice); AXFreeVoice(voice); }
void Priorities()
{
    std::vector<_AXVPB*> voices;
    for (int i = 0; i < kVoiceCount; i++) voices.push_back(Voice(kSteady, 4, true, -200, 64, i ? 1 : 2, i < 2 ? OnLostFree : OnLost));
    Check(std::count(voices.begin(), voices.end(), (_AXVPB*)0) == 0, "64 voices");
    std::vector<_AXVPB*> sorted = voices;
    std::sort(sorted.begin(), sorted.end());
    Check(std::unique(sorted.begin(), sorted.end()) == sorted.end(), "all of them different");
    Check(!Voice(kSteady, 4, true, 0, 0, 1) && !sLosses, "no voice for one of the same priority");
    _AXVPB* high = Voice(kSteady, 4, true, 0, 0, 31, OnLost);
    Check(sLosses == 1 && sLost == voices[1] && high == voices[1], "the oldest one of the lowest priority is lost");
    high = Voice(kSteady, 4, true, 0, 0, 31, OnLost);
    Check(sLosses == 2 && sLost == voices[2] && high == voices[2], "then the next");
    AXSetVoicePriority(voices[3], 5);
    high = Voice(kSteady, 4, true, 0, 0, 31, OnLost);
    Check(sLosses == 3 && high == voices[4], "but not one that has become more important");
    Hear(2);
    for (_AXVPB* voice : voices) Free(voice);
    Hear(30);
    Check(sLeft.back() == 0, "silence at the end");
}

void Reverb()
{
    static ReverbEffect reverb;
    static AuxBuffers buffers;
    reverb.settings = { 0.96f, 0.6f, 2.86f, 0.73f, 0.07f };       // the cave
    AXFXReverbStdInit(&reverb);
    Sum sum;
    U32 seed = 1;
    int last = 0;
    for (int tick = 0; tick < 2000; tick++) {
        for (int i = 0; i < kTickPairs; i++) {
            seed = seed * 1103515245u + 12345u;
            buffers.left[i] = tick < 100 ? (int)(seed >> 16 & 0x7FFF) - 0x4000 : 0;
            buffers.right[i] = tick == 0 && i == 0 ? 30000 : 0;
        }
        AXFXReverbStdCallback(&buffers, &reverb);
        for (int i = 0; i < kTickPairs; i++) {
            sum.Add(buffers.left[i]);
            sum.Add(buffers.right[i]);
            if (buffers.left[i]) last = tick;
        }
    }
    AXFXReverbStdShutdown(&reverb);
    Check(sum.Is(0xb390899d43d23ebb), "the reverb, sample by sample");
    Check(last > 500 && last < 1900, "and it dies away");
}
}

int main(int, char**)
{
    MakeSounds();
    AIInit(0);
    AXInit();
    AXSetCompressor(0);
    MIXInit();
    MIXSetSoundMode(1);
    AXRegisterCallback([] { MIXUpdateSettings(); });
    Ai__AddSink(Listen);
    Hear(1);
    Volumes();
    End();
    Streams();
    Priorities();
    Reverb();
    printf("%d faults\n", sBad);
    fflush(stdout);
    _exit(sBad != 0);
}
