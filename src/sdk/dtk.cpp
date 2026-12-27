// After runtime/src/dtk.h of the older app; the same numbers as adpcm_dtk of FFmpeg.
#include "dtk.h"

namespace {
int Cut(int value, int least, int most) { return value < least ? least : value > most ? most : value; }
}

// Bytes 0 and 1: filter and shift of left and right. 2 and 3 repeat them. Then 28 bytes with a sample of left in the lower half and one of right in the upper.
void Dtk__Decode(const U8* block, DtkHistory& h, S16 (*pairs)[2])
{
    static const int kLast[4] = { 0, 0x3C, 0x73, 0x62 }, kBefore[4] = { 0, 0, 0x34, 0x37 };
    for (int side = 0; side < 2; side++) {
        int filter = block[side] >> 4, shift = block[side] & 15;
        if (filter > 3) filter = 0;
        for (int i = 0; i < kDtkPairs; i++) {
            int bits = side ? block[4 + i] >> 4 : block[4 + i] & 15;
            int guess = Cut((h.last[side] * kLast[filter] - h.before[side] * kBefore[filter] + 0x20) >> 6, -0x200000, 0x1FFFFF);
            int sample = ((((bits ^ 8) - 8) * 0x1000) >> shift) * 64 + guess;
            pairs[i][side] = Cut(sample >> 6, -0x8000, 0x7FFF);
            h.before[side] = h.last[side];
            h.last[side] = sample;
        }
    }
}
