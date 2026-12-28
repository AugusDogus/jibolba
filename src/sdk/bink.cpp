// The Bink library: reads the file, keeps the time, gives pictures and sound to the game. movies/decoder.h decodes.
#include "bink.h"
#include "ai.h"
#include "dvd.h"
#include "game/functions.h"
#include "os_time.h"
#include "port/sdk.h"
#include "vi.h"
#include <algorithm>
#include <map>
#include <math.h>
#include <numeric>
#include <stdio.h>

struct SoundRate {
    int steps, stride;                  // pair n of the output lies at n * stride / steps
    std::vector<float> weights;         // 32 (kTaps) for each of the places
};

// What the game sees of an open movie (graphics/movie_player.cpp), and behind it what belongs to the port.
struct Bink {
    U32 width, height;
    U32 frames;
    U32 frameNum;                       // the one that BinkDoFrame decodes next or has decoded, from 1 on
    U32 lastFrameNum;
    U32 frameRate, frameRateDiv;        // so many frames in so many seconds
    U32 readError;                      // the disc cannot be read; the game closes the movie and shows its message

    std::string path;
    int entry;                          // of the file on the disc
    int tracks;
    std::vector<U32> offsets;           // of the frames, and the end of the last one
    std::vector<bool> isKey;
    std::unique_ptr<MovieDecoder> decoder;          // 0: a black picture without sound
    MoviePicture picture = {};
    U32 decoded = 0;                    // number of the last frame that went through the decoder
    int damaged = 0;
    long long start = 0;                // the retrace of the first frame

    int soundRate = 0, soundChannels = 0;
    const SoundRate* rate = nullptr;
    float volume = 0;
    std::vector<float> samples;         // decoded and still needed, the channels in turn
    long long firstPair = 0;            // place of the first one in the whole track
    long long played = 0;               // pairs of the output, since the first frame
    int missing = 0;
};

namespace {
enum { kSurface32A = 5 };               // the pixel format that the game asks for
enum { kOutputRate = kPairsPerSecond };
enum { kMostTracks = 16, kMostFrames = 100000, kMostSize = 1024, kMostRate = 10000000, kMostRateDiv = 1000000 };       // the size of the largest texture; BinkWait has room for the numbers
enum { kTrackIsStereo = 0x2000, kTrackIsDct = 0x1000 };

MovieDecoderMaker sMaker;
bool sKeepTime;
Bink* sOpen;                            // the game plays one movie at a time

U32 Little(const U8* p) { return p[0] | p[1] << 8 | p[2] << 16 | (U32)p[3] << 24; }

// ---- The file: a head, for each track its size, kind and number, then the places of the frames. Numbers are little-endian. ----
bool ReadHead(Bink* movie, MovieFormat* format)
{
    U8 head[44];
    if (Disc__ReadFile(movie->entry, 0, head, sizeof(head)) != sizeof(head) || memcmp(head, "BIK", 3)) return false;
    memcpy(format->signature, head, 4);
    movie->frames = Little(head + 8);
    movie->width = Little(head + 20);
    movie->height = Little(head + 24);
    movie->frameRate = Little(head + 28);
    movie->frameRateDiv = Little(head + 32);
    movie->tracks = Little(head + 40);
    if (!movie->frames || movie->frames > kMostFrames || !movie->width || movie->width > kMostSize || !movie->height || movie->height > kMostSize ||
        !movie->frameRate || movie->frameRate > kMostRate || !movie->frameRateDiv || movie->frameRateDiv > kMostRateDiv || (U32)movie->tracks > kMostTracks) return false;
    format->width = movie->width;
    format->height = movie->height;
    format->flags = Little(head + 36);
    format->soundRate = format->soundChannels = 0;
    std::vector<U8> rest(movie->tracks * 12 + (movie->frames + 1) * 4);
    if (Disc__ReadFile(movie->entry, sizeof(head), rest.data(), rest.size()) != (int)rest.size()) return false;
    if (movie->tracks) {
        U32 kind = Little(&rest[movie->tracks * 4]);
        format->soundRate = kind & 0xFFFF;
        format->soundChannels = kind >> 16 & kTrackIsStereo ? 2 : 1;
        format->soundIsDct = kind >> 16 & kTrackIsDct;
    }
    for (U32 i = 0; i <= movie->frames; i++) {
        U32 offset = Little(&rest[movie->tracks * 12 + i * 4]);
        movie->isKey.push_back(offset & 1);         // no frame begins at an odd place
        movie->offsets.push_back(offset & ~1u);
        if (i && movie->offsets[i] < movie->offsets[i - 1]) return false;
    }
    return true;
}

// ---- Sound ----
// The track has another rate than the output, so each pair of the output is weighed out of kTaps pairs of the track. The places between two pairs of the
// track repeat after so many pairs of the output as SoundRate has steps.
enum { kTaps = 32 };
std::map<int, SoundRate> sRates;        // they stay: a copy may still use the one of the movie before

const SoundRate* PrepareRate(int rate)
{
    SoundRate& r = sRates[rate];
    if (r.steps) return &r;
    int common = std::gcd(rate, (int)kOutputRate);
    r.steps = kOutputRate / common;
    r.stride = rate / common;
    r.weights.resize(r.steps * kTaps);
    const double pi = 3.14159265358979323846;
    double cutoff = std::min(1.0, (double)kOutputRate / rate) * 0.94;      // what is higher than the output can carry would come back as a wrong tone
    for (int step = 0; step < r.steps; step++) {
        float* weights = &r.weights[step * kTaps];
        double sum = 0;
        for (int i = 0; i < kTaps; i++) {
            double x = i - (kTaps / 2 - 1) - (double)step / r.steps;
            double window = 0.42 + 0.5 * cos(pi * x / (kTaps / 2)) + 0.08 * cos(2 * pi * x / (kTaps / 2));
            weights[i] = fabs(x) < 1e-9 ? cutoff : sin(pi * x * cutoff) / (pi * x) * window;
            sum += weights[i];
        }
        for (int i = 0; i < kTaps; i++) weights[i] /= sum;
    }
    return &r;
}

void DropPlayedSamples(Bink* movie)
{
    long long pairs = movie->samples.size() / movie->soundChannels;
    long long needed = std::clamp(movie->played * movie->rate->stride / movie->rate->steps - kTaps - movie->firstPair, 0ll, pairs);
    movie->samples.erase(movie->samples.begin(), movie->samples.begin() + needed * movie->soundChannels);
    movie->firstPair += needed;
}

// ---- Pictures ----
// Brightness and colour of the console's library, to the last bit (tests/movies).
struct ColorTables {
    int light[256], redOfV[256], greenOfU[256], greenOfV[256], blueOfU[256];
    ColorTables()
    {
        for (int i = 0; i < 256; i++) {
            int c = i - 128;
            light[i] = i <= 16 ? 0 : i <= 234 ? (i - 16) * 38154 / 32768 : 254;
            redOfV[i] = c * 52299 / 32768;
            greenOfU[i] = -(c * 12837 / 32768);
            greenOfV[i] = -(c * 26639 / 32768);
            blueOfU[i] = c * 66101 / 32768;
        }
    }
};
U8 Clamp(int value) { return value < 0 ? 0 : value > 255 ? 255 : value; }

// GX_TF_RGBA8: blocks of 4 by 4 pixels, 16 pairs of alpha and red, then 16 pairs of green and blue. The console's library leaves alpha at 0.
void WriteTiles(const MoviePicture& picture, int width, int height, U8* to, int blocksInRow)
{
    static const ColorTables tables;
    for (int y = 0; y < height; y++) {
        const U8* light = picture.planes[0] + y * picture.pitches[0];
        const U8* u = picture.planes[1] + y / 2 * picture.pitches[1];
        const U8* v = picture.planes[2] + y / 2 * picture.pitches[2];
        U8* row = to + y / 4 * blocksInRow * 64 + y % 4 * 8;
        for (int x = 0; x < width; x++) {
            U8* pixel = row + x / 4 * 64 + x % 4 * 2;
            int l = tables.light[light[x]], blue = u[x / 2], red = v[x / 2];
            pixel[0] = 0;
            pixel[1] = Clamp(l + tables.redOfV[red]);
            pixel[32] = Clamp(l + tables.greenOfU[blue] + tables.greenOfV[red]);
            pixel[33] = Clamp(l + tables.blueOfU[blue]);
        }
    }
}

// A frame has for each track its length in bytes and so many bytes, the first 4 of which are the length of the decoded sound; the picture is the rest.
bool DecodeFrame(Bink* movie, const std::vector<U8>& frame)
{
    bool good = true;
    size_t at = 0;
    for (int track = 0; track < movie->tracks; track++) {
        if (frame.size() - at < 4) return false;
        U32 size = Little(&frame[at]);
        at += 4;
        if (size > frame.size() - at) return false;
        if (track == 0 && size >= 4 && movie->soundChannels) {
            size_t before = movie->samples.size(), wanted = Little(&frame[at]) / 2;
            good &= movie->decoder->DecodeSound(&frame[at], size, &movie->samples);
            // Whole blocks come out; and a damaged one must not move what follows.
            if (wanted <= (size_t)movie->soundRate * movie->soundChannels * 4) movie->samples.resize(before + wanted);
        }
        at += size;
    }
    return movie->decoder->DecodePicture(frame.data() + at, frame.size() - at, movie->isKey[movie->frameNum - 1], &movie->picture) && good;
}

// The next tick of the track from its pair `first` on. Returns how many pairs of the track were not there yet.
int MixTrack(const SoundRate& r, const std::vector<float>& samples, int channels, long long firstPair, long long first, float loudness, S32 (*mix)[2])
{
    const int right = channels - 1;
    const long long pairs = samples.size() / channels;
    int missing = 0;
    for (int n = 0; n < kTickPairs; n++) {
        long long place = (first + n) * r.stride;
        const float* weights = &r.weights[place % r.steps * kTaps];
        long long from = place / r.steps - (kTaps / 2 - 1) - firstPair;
        if (from + kTaps / 2 - 1 >= pairs) missing++;
        float sums[2] = { 0, 0 };
        for (int i = 0; i < kTaps; i++) {
            if (from + i < 0 || from + i >= pairs) continue;
            const float* pair = &samples[(from + i) * channels];
            sums[0] += pair[0] * weights[i];
            sums[1] += pair[right] * weights[i];
        }
        for (int side = 0; side < 2; side++) mix[n][side] += (S32)lrintf(sums[side] * loudness);
    }
    return missing;
}

// A source of sound (ai.h).
void AddSound(S32 (*mix)[2])
{
    Bink* movie = sOpen;
    if (!movie || !movie->decoded) return;
    long long first = movie->played;
    movie->played += kTickPairs;
    if (movie->decoder && movie->soundChannels) movie->missing += MixTrack(*movie->rate, movie->samples, movie->soundChannels, movie->firstPair, first, movie->volume * 32768, mix);
}

// What is decoded goes on without the game (sound_ahead.h).
struct Copy {
    const SoundRate* rate;
    std::vector<float> samples;
    int channels = 0;                   // 0: there is no sound
    long long firstPair, played;
    float loudness;
} sKept, sCopy;
void Keep()
{
    const Bink* m = sOpen;
    sKept.channels = 0;
    if (!m || !m->decoded || !m->decoder || !m->soundChannels) return;
    sKept.rate = m->rate;
    sKept.samples = m->samples;
    sKept.channels = m->soundChannels;
    sKept.firstPair = m->firstPair;
    sKept.played = m->played;
    sKept.loudness = m->volume * 32768;
}
void Begin() { sCopy = sKept; }
void AddCopy(S32 (*mix)[2])
{
    if (!sCopy.channels) return;
    MixTrack(*sCopy.rate, sCopy.samples, sCopy.channels, sCopy.firstPair, sCopy.played, sCopy.loudness, mix);
    sCopy.played += kTickPairs;
}
}

void Movies__Use(MovieDecoderMaker decoder) { sMaker = decoder; }
void Movies__KeepTime() { sKeepTime = true; }

MovieProgress Movies__Progress()
{
    if (!sOpen) return {};
    return { sOpen->path, (int)sOpen->decoded, (int)sOpen->frames, (int)sOpen->played, sOpen->missing, sOpen->damaged };
}

extern "C" {
// The memory of the console's library comes from the game. This one has its own, so that the game's heap is the same with and without a decoder.
void RADSetMemory(void* (*)(int size), int (*)(void* memory)) {}
int BinkSetSoundSystem(void*, void*)
{
    static bool done;
    if (!done) Ai__AddSource(AddSound, { Keep, Begin, AddCopy });
    return done = true;
}
void BinkOpenNGCSound() {}

int Bink__IsReady() { return sMaker || sKeepTime; }

Bink* BinkOpen(const char* path, int)
{
    if (!Bink__IsReady()) return 0;
    std::unique_ptr<Bink> movie(new Bink());
    movie->path = path;
    movie->entry = DVDConvertPathToEntrynum(path);
    MovieFormat format;
    if (!ReadHead(movie.get(), &format)) {
        fprintf(stderr, "The movie %s is damaged or cannot be read. It is left out.\n", path);
        return 0;
    }
    if (sMaker) {
        movie->decoder = sMaker(format);
        if (!movie->decoder) fprintf(stderr, "The movie %s has a format that the decoder does not know (%.4s). The picture stays black.\n", path, format.signature);
    }
    if (movie->decoder && format.soundRate) {
        movie->soundRate = format.soundRate;
        movie->soundChannels = format.soundChannels;
        movie->rate = PrepareRate(format.soundRate);
    }
    movie->frameNum = 1;
    BinkSetVolume(movie.get(), 0, 32767);
    return sOpen = movie.release();
}

void BinkClose(Bink* movie)
{
    if (sOpen == movie) sOpen = 0;
    delete movie;
}

// 0 to 32768. The curve of the console's library, and its 26616 / 32768 for each side of a sound in the middle.
int BinkSetVolume(void* p, int, int volume)
{
    ((Bink*)p)->volume = powf(std::clamp(volume, 0, 32767) / 32767.0f, 5.0f / 3) * (26616 / 32768.0f);
    return 0;
}

// Decodes the frame. What is wrong with it is said once for each movie; the time goes on.
int BinkDoFrame(void* p)
{
    Bink* movie = (Bink*)p;
    if (movie->readError || movie->decoded == movie->frameNum) return 0;
    if (!movie->decoded) movie->start = gRetraces;
    if (movie->decoder) {
        U32 offset = movie->offsets[movie->frameNum - 1], size = movie->offsets[movie->frameNum] - offset;
        std::vector<U8> frame;
        // A length that no frame has comes from a damaged table.
        if (size < 1 << 24) frame.resize(size);
        int got = Disc__ReadFile(movie->entry, offset, frame.data(), frame.size());
        if (got < 0) { movie->readError = 1; return 1; }
        if (movie->soundChannels) DropPlayedSamples(movie);
        if (((U32)got != size || !DecodeFrame(movie, frame)) && movie->damaged++ == 0)
            fprintf(stderr, "Frame %u of the movie %s is damaged. The movie goes on with the picture before.\n", movie->frameNum, movie->path.c_str());
    }
    movie->decoded = movie->lastFrameNum = movie->frameNum;
    return 0;
}

// `pitch` is that of an image in rows, 4 bytes for a pixel. The image that the graphics chip wants has blocks instead.
int BinkCopyToBuffer(void* p, void* to, int pitch, int height, int x, int y, int format)
{
    Bink* movie = (Bink*)p;
    if (format != kSurface32A || x || y || pitch < (int)movie->width * 4 || height < (int)movie->height) {
        fprintf(stderr, "BinkCopyToBuffer: format %d, place %d %d, %d bytes by %d are not supported. The picture of %s stays as it is.\n", format, x, y, pitch, height, movie->path.c_str());
        return 1;
    }
    int blocks = (pitch / 4 + 3) / 4;
    if (movie->picture.planes[0]) WriteTiles(movie->picture, movie->width, movie->height, (U8*)to, blocks);
    else memset(to, 0, blocks * 64 * ((height + 3) / 4));
    return 0;
}

int BinkNextFrame(void* p)
{
    Bink* movie = (Bink*)p;
    movie->lastFrameNum = movie->frameNum;
    movie->frameNum = movie->frameNum < movie->frames ? movie->frameNum + 1 : 1;
    return 0;
}

// Whether it is too early for the next frame. The game asks again and again without waiting for anything, so the time has to pass in here. A frame comes with
// the retrace that is nearest to its time. None is left out: a movie that is late gets one with each retrace until it has caught up.
int BinkWait(void* p)
{
    Bink* movie = (Bink*)p;
    if (!movie->decoded || movie->readError) return 0;
    long long halves = (gRetraces - movie->start) * 2 + 1;          // retraces passed, and half a one more
    if (halves * kTicksPerRetrace * movie->frameRate >= 2ll * movie->decoded * movie->frameRateDiv * kTicksPerSecond) return 0;
    VIWaitForRetrace();
    return 1;
}
}
