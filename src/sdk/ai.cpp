// The ticks of the sound, and the music that the drive reads from the disc and sends to the audio interface without the processor.
#include "ai.h"
#include "sound_ahead.h"
#include "dtk.h"
#include "dvd.h"
#include "dvd_callbacks.h"
#include "vi.h"
#include "game/functions.h"
#include <math.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

long long gSoundTicks;
bool gMusicAlone;

namespace {
std::vector<SoundSource> sSources;
std::vector<SoundSink> sSinks;
std::vector<SoundCopy> sCopies;
double sDue;                            // ticks that the retraces have made due

// ---- The music ----
struct {
    bool on;                            // AISetStreamPlayState
    int volume[2];                      // 0 to 255
    int pairsPlayed;                    // at 48,000 a second
} sPlay;
bool sKeepsCopies;                      // sound_ahead::Start

// Goes from 48,000 to 32,000 pairs a second. Each pair of the result lies on a pair of the music or in the middle between two.
enum { kBefore = 7, kBehind = 8, kTaps = kBefore + 1 + kBehind, kMusicPairs = kTickPairs * 3 / 2, kReadAhead = 12, kBuffer = 512, kSilence = 8 };
enum { kPiece = 0x8000 };                // of the file, 0.6 s
typedef std::shared_ptr<const std::vector<U8>> Piece;
struct Music {
    int serial;                         // of the DiscStream that is being decoded
    DtkHistory history;
    unsigned read;                      // bytes of the stream that are decoded
    Piece piece, next;                  // `next` only with copies, which must not wait for the disc: the one that will be read after this one
    unsigned pieceStart, nextStart;
    S16 pairs[kBuffer][2];              // a ring; `decoded` and `position` count from the beginning of the stream and never go back
    long long decoded, position;
    unsigned length;                    // of the stream, whole blocks
    bool stopAtEnd;                     // else it begins again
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
    sMusic.piece = sMusic.next = 0;
    for (int i = 0; i < kSilence; i++) sMusic.pairs[i][0] = sMusic.pairs[i][1] = 0;
    sMusic.decoded = sMusic.position = kSilence;
}

// What is on the disc from there on, 0 if it cannot be read.
Piece ReadPiece(unsigned from)
{
    const unsigned rest = sMusic.length - from;
    std::vector<U8> bytes(rest < kPiece ? rest : kPiece);
    const int got = Disc__ReadFile(gDiscStream.entry, gDiscStream.offset + from, bytes.data(), bytes.size());
    if (got < kDtkBlock) return 0;
    bytes.resize(got);
    return std::make_shared<const std::vector<U8>>(std::move(bytes));
}
bool Has(const Piece& piece, unsigned start, unsigned at) { return piece && at >= start && at + kDtkBlock <= start + piece->size(); }

// The next block, 0 at the end. The drive begins again until it is told to stop at the end. A copy never reads.
const U8* NextBlock(Music& m, bool isCopy)
{
    if (m.read >= m.length) {
        if (m.stopAtEnd || !m.length) return 0;
        m.read = 0;
        m.history = DtkHistory();
    }
    if (!Has(m.piece, m.pieceStart, m.read)) {
        m.piece = Has(m.next, m.nextStart, m.read) && m.nextStart == m.read ? m.next : isCopy ? 0 : ReadPiece(m.read);
        m.next = 0;
        m.pieceStart = m.read;
        if (!m.piece) return 0;
    }
    const U8* block = &(*m.piece)[m.read - m.pieceStart];
    m.read += kDtkBlock;
    return block;
}

// In the tick after the one that took the piece before, so that no tick reads twice.
void ReadNextPiece()
{
    if (!sKeepsCopies || !sMusic.piece || sMusic.next || gDiscStream.finished) return;
    unsigned from = sMusic.pieceStart + sMusic.piece->size();
    if (from >= sMusic.length) from = 0;
    if ((!from && sMusic.stopAtEnd) || from == sMusic.pieceStart) return;
    sMusic.nextStart = from;
    sMusic.next = ReadPiece(from);
}

// false: there is no more.
bool DecodeTo(Music& m, long long end, bool isCopy)
{
    while (m.decoded < end) {
        S16 pairs[kDtkPairs][2];
        const U8* block = NextBlock(m, isCopy);
        if (!block) return false;
        Dtk__Decode(block, m.history, pairs);
        for (int i = 0; i < kDtkPairs; i++, m.decoded++) memcpy(m.pairs[m.decoded % kBuffer], pairs[i], sizeof(pairs[i]));
    }
    return true;
}

void MixMusic(Music& m, const int (&volume)[2], S32 (*mix)[2])
{
    for (int i = 0; i < kTickPairs; i++) {
        const long long first = m.position + i * 3 / 2 - kBefore;
        const int half = i & 1;
        if (first + kTaps >= m.decoded) break;
        double sum[2] = { 0, 0 };
        for (int k = 0; k < kTaps; k++) for (int side = 0; side < 2; side++) sum[side] += kFilter[half][k] * m.pairs[(first + k) % kBuffer][side];
        for (int side = 0; side < 2; side++) mix[i][side] += (int)lround(sum[side] / kFilterSum[half] * volume[side] / 255.0);
    }
    m.position += kMusicPairs;
}

void AddMusic(S32 (*mix)[2])
{
    if (!gDiscStream.prepared || !sPlay.on) return;
    const bool isNew = sMusic.serial != gDiscStream.serial;
    if (isNew) BeginStream();
    sMusic.length = gDiscStream.length & ~(kDtkBlock - 1u);
    sMusic.stopAtEnd = gDiscStream.stopAtEnd;
    if (!isNew) ReadNextPiece();
    if (!gDiscStream.finished && !DecodeTo(sMusic, sMusic.position + kMusicPairs + kReadAhead, false)) gDiscStream.finished = !Disc__IsGone();
    if (Disc__IsGone()) return;         // the game begins the stream again when the disc is back
    MixMusic(sMusic, sPlay.volume, mix);
    sPlay.pairsPlayed += kMusicPairs;
}

struct MusicCopy { Music music; int volume[2]; bool on; } sKeptMusic, sMusicCopy;
void KeepMusic() { sKeptMusic = { sMusic, { sPlay.volume[0], sPlay.volume[1] }, gDiscStream.prepared && sPlay.on && sMusic.serial == gDiscStream.serial && !gDiscStream.finished && !Disc__IsGone() }; }
void BeginMusicCopy() { sMusicCopy = sKeptMusic; }
void AddMusicCopy(S32 (*mix)[2])
{
    if (!sMusicCopy.on) return;
    DecodeTo(sMusicCopy.music, sMusicCopy.music.position + kMusicPairs + kReadAhead, true);
    MixMusic(sMusicCopy.music, sMusicCopy.volume, mix);
}

// ---- The ticks ----
void Cut(const S32 (*mix)[2], S16 (*pairs)[2])
{
    for (int i = 0; i < kTickPairs; i++) for (int side = 0; side < 2; side++) pairs[i][side] = mix[i][side] < -0x8000 ? -0x8000 : mix[i][side] > 0x7FFF ? 0x7FFF : mix[i][side];
}

void Tick()
{
    InterruptScope scope;
    S32 mix[kTickPairs][2] = {}, unheard[kTickPairs][2] = {};
    S16 pairs[kTickPairs][2];
    gSoundTicks++;
    AddMusic(mix);
    for (size_t i = 0; i < sSources.size(); i++) sSources[i](gMusicAlone ? unheard : mix);
    Cut(mix, pairs);
    for (size_t i = 0; i < sSinks.size(); i++) sSinks[i](pairs, kTickPairs);
}

int TicksOfRetrace()
{
    sDue += 16.6833 / 5;                // a retrace has 16.6833 ms
    int ticks = (int)sDue;
    sDue -= ticks;
    return ticks;
}

// ---- The copies ----
std::mutex sCopyLock;
long long sKeptAt;                      // gSoundTicks of the kept ones
std::atomic<long long> sTicksMade;      // gSoundTicks, for the thread that goes on with them

void KeepCopies()
{
    std::lock_guard lock(sCopyLock);
    KeepMusic();
    for (const SoundCopy& copy : sCopies) copy.keep();
    sKeptAt = gSoundTicks;
}

void OnRetrace()
{
    for (int i = TicksOfRetrace(); i > 0; i--) {
        Tick();
        sTicksMade = gSoundTicks;
    }
    if (sKeepsCopies) KeepCopies();
}
}

namespace sound_ahead {
void Start() { sKeepsCopies = true; }

bool Next(bool anew, short (*pairs)[2])
{
    std::lock_guard lock(sCopyLock);
    if (anew) {
        if (!sKeptAt || sKeptAt != sTicksMade) return false;        // the game is in the middle of a retrace
        BeginMusicCopy();
        for (const SoundCopy& copy : sCopies) copy.begin();
    }
    S32 mix[kTickPairs][2] = {};
    AddMusicCopy(mix);
    for (const SoundCopy& copy : sCopies) copy.add(mix);
    Cut(mix, pairs);
    return true;
}
}

void Ai__AddSource(SoundSource source, const SoundCopy& copy)
{
    std::lock_guard lock(sCopyLock);
    sSources.push_back(source);
    sCopies.push_back(copy);
}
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
