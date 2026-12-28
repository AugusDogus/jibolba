#pragma once
// tape_run --sound-ahead: what the copy of the sound (sdk/sound_ahead.h) says will come, against what the game then makes. After every kEvery retraces half a second is asked for. Its
// first tick has to be the game's: nothing new can be heard so soon, but for the volume of the music, which the game may change in each retrace. Later ones are like it only for as long as nothing new begins, so of these there are
// just numbers. That the copy does not touch the game shows in the run itself, which has to be the same as without this option.
#include "sdk/ai.h"
#include "sdk/sound_ahead.h"
#include "sdk/vi.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace sound_ahead_check {
enum { kEvery = 47, kTicks = 100 };
inline short sLent[kTicks][kTickPairs][2];
inline int sAt = kTicks, sAsked, sFirstWrong, sLoud;
inline double sAlike[kTicks];
inline int sCount[kTicks];

inline void Compare(const S16 (*pairs)[2], int)
{
    if (sAt >= kTicks) return;
    const auto& lent = sLent[sAt];
    if (sAt == 0) sFirstWrong += memcmp(lent, pairs, sizeof(lent)) != 0;
    double both = 0, a = 0, b = 0;
    for (int i = 0; i < kTickPairs; i++) for (int side = 0; side < 2; side++) both += lent[i][side] * pairs[i][side], a += lent[i][side] * lent[i][side], b += pairs[i][side] * pairs[i][side];
    if (a + b > 2 * kTickPairs * 100.0 * 100.0) { sAlike[sAt] += 2 * both / (a + b); sCount[sAt]++; }
    sAt++;
}
inline void Ask()
{
    if (gRetraces % kEvery || !gSoundTicks) return;
    if (!sound_ahead::Next(true, sLent[0])) return;
    for (int i = 1; i < kTicks; i++) sound_ahead::Next(false, sLent[i]);
    sAsked++;
    sAt = 0;
}
inline void Start()
{
    sound_ahead::Start();
    Ai__AddSink(Compare);
    Retrace__On(kRetraceDisc, Ask);         // right behind the sound of the retrace
}
// Returns whether all is good.
inline bool End()
{
    printf("sound ahead: asked %d times, %d first ticks were not the game's; alike", sAsked, sFirstWrong);
    for (int i : { 0, 9, 19, 39, 59, 79, 99 }) printf(" %.3f after %d ms", sCount[i] ? sAlike[i] / sCount[i] : 1, (i + 1) * 5);
    printf("\n");
    return sAsked && sFirstWrong <= sAsked / 5 && (!sCount[0] || sAlike[0] / sCount[0] > 0.99);
}
}
