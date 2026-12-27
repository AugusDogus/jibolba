#pragma once
// Keeps what the game plays in a file, as sound.wav of the reference has it: 32 kHz, stereo, 16 bits.
#include "sdk/ai.h"
#include <bit>
#include <stdio.h>

inline FILE* gSoundFile;
inline long long gSoundPairs;

inline bool SoundFile__Head()
{
    static_assert(std::endian::native == std::endian::little);      // so are the numbers of a .wav file
    const U32 bytes = (U32)(gSoundPairs * 4);
    const struct { char riff[4]; U32 rest; char wave[8]; U32 size; U16 pcm, channels; U32 rate, bytesPerSecond; U16 bytesPerPair, bits; char data[4]; U32 bytes; } head =
        { { 'R', 'I', 'F', 'F' }, bytes + 36, { 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ' }, 16, 1, 2, kPairsPerSecond, kPairsPerSecond * 4, 4, 16, { 'd', 'a', 't', 'a' }, bytes };
    static_assert(sizeof(head) == 44);
    return !fseek(gSoundFile, 0, SEEK_SET) && fwrite(&head, sizeof(head), 1, gSoundFile) == 1;
}
inline bool SoundFile__Open(const char* path)
{
    gSoundFile = fopen(path, "wb");
    if (!gSoundFile || !SoundFile__Head()) return false;
    Ai__AddSink([](const S16 (*pairs)[2], int count) { gSoundPairs += fwrite(pairs, 4, count, gSoundFile); });
    return true;
}
inline bool SoundFile__Close() { return !gSoundFile || (SoundFile__Head() && !ferror(gSoundFile) && !fclose(gSoundFile)); }
