// The ticks of the sound, and the music that the drive reads from the disc and sends to the audio interface without the processor.
#include "ai.h"
#include "dtk.h"
#include "dvd.h"
#include "dvd_callbacks.h"
#include "vi.h"
#include "game/functions.h"
#include <math.h>
#include <vector>

long long gSoundTicks;
bool gMusicAlone;

namespace {
std::vector<SoundSource> sSources;
std::vector<SoundSink> sSinks;
double sDue;                            // ticks that the retraces have made due

// ---- The music ----
struct {
    bool on;                            // AISetStreamPlayState
    int volume[2];                      // 0 to 255
    int pairsPlayed;                    // at 48,000 a second
} sPlay;

// Goes from 48,000 to 32,000 pairs a second. Each pair of the result lies on a pair of the music or in the middle between two.
enum { kBefore = 7, kBehind = 8, kTaps = kBefore + 1 + kBehind, kMusicPairs = kTickPairs * 3 / 2, kReadAhead = 12, kBuffer = 512, kSilence = 8 };
struct {
    int serial;                         // of the DiscStream that is being decoded
    DtkHistory history;
    unsigned read;                      // bytes of the stream that are decoded
    std::vector<U8> piece;
    unsigned pieceStart;
    S16 pairs[kBuffer][2];              // a ring; `decoded` and `position` count from the beginning of the stream and never go back
    long long decoded, position;
} sMusic;

// h(t) = sin(2 pi f t) / (pi t) * (1 + cos(pi t / 8.5)) / 2, f = 15,500 / 48,000, for t = -7 to 8 and -7.5 to 7.5. As numbers, so that every system has the same.
const double kFilter[2][kTaps] = {
    { 0.0033982346840555496, -0.0040336531504073471, -0.015244091792137281, 0.041979114337055465, -0.014963193963483499, -0.10978894189996079, 0.27584442947134186, 0.64583333333333337,
      0.27584442947134186, -0.10978894189996079, -0.014963193963483499, 0.041979114337055465, -0.015244091792137281, -0.0040336531504073471, 0.0033982346840555496, -0.00016936970942749881 },
    { 0.0006755038863816953, 0.0037223031941760357, -0.01582458950554046, 0.0093194268485220812, 0.042271591863549583, -0.095487570796297522, 0.019242150148029928, 0.53601636744213288,
      0.53601636744213288, 0.019242150148029928, -0.095487570796297522, 0.042271591863549583, 0.0093194268485220812, -0.01582458950554046, 0.0037223031941760357, 0.0006755038863816953 },
};
const double kFilterSum[2] = { 1.0000477589968337, 0.99987036616190839 };

void BeginStream()
{
    sMusic.serial = gDiscStream.serial;
    sMusic.history = DtkHistory();
    sMusic.read = 0;
    sMusic.piece.clear();
    for (int i = 0; i < kSilence; i++) sMusic.pairs[i][0] = sMusic.pairs[i][1] = 0;
    sMusic.decoded = sMusic.position = kSilence;
}

// The next block, 0 at the end. The drive begins again until it is told to stop at the end.
const U8* NextBlock()
{
    const unsigned length = gDiscStream.length & ~(kDtkBlock - 1u);
    if (sMusic.read >= length) {
        if (gDiscStream.stopAtEnd || !length) return 0;
        sMusic.read = 0;
        sMusic.history = DtkHistory();
    }
    if (sMusic.read < sMusic.pieceStart || sMusic.read + kDtkBlock > sMusic.pieceStart + sMusic.piece.size()) {
        const unsigned rest = length - sMusic.read;
        sMusic.piece.resize(rest < 0x8000 ? rest : 0x8000);
        sMusic.pieceStart = sMusic.read;
        int got = Disc__ReadFile(gDiscStream.entry, gDiscStream.offset + sMusic.read, sMusic.piece.data(), sMusic.piece.size());
        sMusic.piece.resize(got < 0 ? 0 : got);
        if (got < kDtkBlock) return 0;
    }
    const U8* block = &sMusic.piece[sMusic.read - sMusic.pieceStart];
    sMusic.read += kDtkBlock;
    return block;
}

void DecodeTo(long long end)
{
    while (sMusic.decoded < end && !gDiscStream.finished) {
        S16 pairs[kDtkPairs][2];
        const U8* block = NextBlock();
        if (!block) { gDiscStream.finished = !Disc__IsGone(); return; }
        Dtk__Decode(block, sMusic.history, pairs);
        for (int i = 0; i < kDtkPairs; i++, sMusic.decoded++) memcpy(sMusic.pairs[sMusic.decoded % kBuffer], pairs[i], sizeof(pairs[i]));
    }
}

void AddMusic(S32 (*mix)[2])
{
    if (!gDiscStream.prepared || !sPlay.on) return;
    if (sMusic.serial != gDiscStream.serial) BeginStream();
    DecodeTo(sMusic.position + kMusicPairs + kReadAhead);
    if (Disc__IsGone()) return;         // the game begins the stream again when the disc is back
    for (int i = 0; i < kTickPairs; i++) {
        const long long first = sMusic.position + i * 3 / 2 - kBefore;
        const int half = i & 1;
        if (first + kTaps >= sMusic.decoded) break;
        double sum[2] = { 0, 0 };
        for (int k = 0; k < kTaps; k++) for (int side = 0; side < 2; side++) sum[side] += kFilter[half][k] * sMusic.pairs[(first + k) % kBuffer][side];
        for (int side = 0; side < 2; side++) mix[i][side] += (int)lround(sum[side] / kFilterSum[half] * sPlay.volume[side] / 255.0);
    }
    sMusic.position += kMusicPairs;
    sPlay.pairsPlayed += kMusicPairs;
}

// ---- The ticks ----
void Tick()
{
    InterruptScope scope;
    S32 mix[kTickPairs][2] = {}, unheard[kTickPairs][2] = {};
    S16 pairs[kTickPairs][2];
    gSoundTicks++;
    AddMusic(mix);
    for (size_t i = 0; i < sSources.size(); i++) sSources[i](gMusicAlone ? unheard : mix);
    for (int i = 0; i < kTickPairs; i++) for (int side = 0; side < 2; side++) pairs[i][side] = mix[i][side] < -0x8000 ? -0x8000 : mix[i][side] > 0x7FFF ? 0x7FFF : mix[i][side];
    for (size_t i = 0; i < sSinks.size(); i++) sSinks[i](pairs, kTickPairs);
}

int TicksOfRetrace()
{
    sDue += 16.6833 / 5;                // a retrace has 16.6833 ms
    int ticks = (int)sDue;
    sDue -= ticks;
    return ticks;
}

void OnRetrace() { for (int i = TicksOfRetrace(); i > 0; i--) Tick(); }
}

void Ai__AddSource(SoundSource source) { sSources.push_back(source); }
void Ai__AddSink(SoundSink sink) { sSinks.push_back(sink); }

extern "C" {
void AIInit(void*)
{
    static bool done;
    if (done) return;
    done = true;
    for (long long i = 0; i < gRetraces; i++) TicksOfRetrace();
    Retrace__On(kRetraceSound, OnRetrace);
}
void AISetDSPSampleRate(int) {}         // the game takes 32,000 and nothing else
void AISetStreamPlayState(int on) { sPlay.on = on != 0; }
void AISetStreamVolLeft(int volume) { sPlay.volume[0] = volume & 255; }
void AISetStreamVolRight(int volume) { sPlay.volume[1] = volume & 255; }
int AIGetStreamSampleCount() { return sPlay.pairsPlayed; }
void AIResetStreamSampleCount(void*) { sPlay.pairsPlayed = 0; }
}
