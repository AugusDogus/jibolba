#pragma once
// The voices of the console's sound library (AX). They are a source of the audio interface (ai.h), so all of it runs in the ticks of the retrace.
#include "ai.h"

struct _AXVPB;
enum { kVoiceCount = 64 };

// For comparisons: without the fading of voices that are cut off, and with the history of a stream's decoder lost at each end of its buffer. So mixes
// the reference (reference/README.md), whose sound is then the same to the last bit.
extern bool gSoundAsReference;

// The auxiliary bus A of one tick, as the function of AXRegisterAuxACallback gets it: what the voices send to the reverb goes in, what is heard comes out.
struct AuxBuffers {
    int left[kTickPairs];
    int right[kTickPairs];
};

// ---- For the copy of the voices (sound_ahead.h) ----
struct AxReverb;
AxReverb* Reverb__New();
void Reverb__Copy(AxReverb* to, const AxReverb* from = 0);      // 0: the game's
void Reverb__Work(AxReverb* reverb, AuxBuffers& buffers);

// ---- For mix.cpp ----
enum Bus { kBusLeft, kBusRight, kBusReverbLeft, kBusReverbRight, kBusCount };
struct Ramp { int now, step; };         // 0x8000 is a factor of 1; the step is added for each sample
struct VoiceVolumes {
    Ramp voice;                         // for all buses
    Ramp buses[kBusCount];
};
int Voice__Index(const _AXVPB* voice);
void Voice__SetVolumes(_AXVPB* voice, const VoiceVolumes& volumes);

[[noreturn]] void Sound__Stop(const char* why);     // the game asks for something that it never does on the console
