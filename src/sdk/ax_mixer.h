#pragma once
// The part of the sound processor: decodes a voice from the auxiliary memory, brings it to the output's rate and adds it to the buses.
#include "ax.h"

struct VoicePlace {             // in the auxiliary memory, in nibbles; 16 are a frame, and the first two of them are its head
    bool loops;
    U32 current, end, loop;     // the sample at `end` is still played
};
struct DecoderState { int head, last, beforeLast; };    // the head of the frame, and the two samples before the next one
struct VoiceDecoder {
    S16 coefs[8][2];
    DecoderState state;
};
struct VoiceSource {
    U32 ratio, fraction;        // source samples for one of the output, and the way behind `older`, 16.16
    int older, newer;           // the output is between these two
};
struct MixerVoice {
    bool running;
    bool streamed;              // the memory behind the loop goes on where the end stops: the decoder keeps its history there
    VoicePlace place;
    VoiceDecoder decoder;
    DecoderState atLoop;
    VoiceSource source;
    VoiceVolumes volumes;
    int last[kBusCount];        // what the voice has added to each bus with its last sample
};

typedef int BusSamples[kBusCount][kTickPairs];
void Mixer__AddVoice(MixerVoice& voice, BusSamples& buses);     // the next tick of a running voice
