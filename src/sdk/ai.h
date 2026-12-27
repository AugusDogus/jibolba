#pragma once
// The audio interface: 32,000 pairs of samples a second, in ticks of 5 ms. The ticks come with the retraces (rule 6 of reference/README.md), never
// with a clock of the host or of its sound device, because the game waits for sounds to end: every run is then the same.
//
// One tick: the music of the disc and then all sources are added up, the sum is cut to 16 bits, and the sinks get it. All of it runs like an interrupt.
#include "port/types.h"

enum { kTickPairs = 160, kPairsPerSecond = 32000 };

extern long long gSoundTicks;                           // since the game started the audio interface (AIInit)

typedef void (*SoundSource)(S32 (*mix)[2]);             // adds its next kTickPairs pairs, left and right, to `mix`
void Ai__AddSource(SoundSource source);                 // in every tick from now on. For the voices (AX) and the movies

extern bool gMusicAlone;                                // for tests: the sources run, but the sinks get the music only

typedef void (*SoundSink)(const S16 (*pairs)[2], int count);
void Ai__AddSink(SoundSink sink);                       // what plays or keeps the sound. The game must not notice it
