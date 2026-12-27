#pragma once
// The format of the music on the disc (.adp files), which the console's drive decodes by itself: blocks of 32 bytes for 28 pairs of samples, 48,000 a second.
#include "port/types.h"

enum { kDtkBlock = 32, kDtkPairs = 28 };

struct DtkHistory { S32 last[2], before[2]; };          // samples of left and right in 1/64; all 0 at the beginning of a file
void Dtk__Decode(const U8* block, DtkHistory& history, S16 (*pairs)[2]);
