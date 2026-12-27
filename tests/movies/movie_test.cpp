// Plays the movies of the disc through src/sdk/bink.cpp in the way the game does, without the game, and compares the decoder with the console's.
//   movie_test IMAGE [--console MAIN_DOL SYMBOLS FRAMES] [--only NAME] [--list]
// For each movie: every frame has to be decoded and shown for its time, and the sound may not be apart from the picture or have holes.
// --console: main.dol decodes the first FRAMES frames as well, in the interpreter of tests/functions. Each pixel has to be the same. A sample may differ by 2
// of 32768, which is rounding.
#include "game/functions.h"
#include "port/sdk.h"
#include "sdk/ai.h"
#include "sdk/bink.h"
#include "sdk/dvd.h"
#include "sdk/os_time.h"
#include "sdk/vi.h"
#include "tests/functions/console.h"
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

namespace {
int sFaults;
template <typename... A> void Fault(const std::string& movie, const char* format, A... values)
{
    printf("BAD  %s: ", movie.c_str());
    printf(format, values...);
    printf("\n");
    sFaults++;
}
U32 Little(const U8* p) { return p[0] | p[1] << 8 | p[2] << 16 | (U32)p[3] << 24; }

struct Head { U32 width, height, frames, frameNum, lastFrameNum, rate, rateDiv, readError; };       // what the game sees; width and height stand first there, too

// ---- Playing ----
long long sLoud;                        // samples that are not 0
void Listen(const S16 (*pairs)[2], int count) { for (int i = 0; i < count; i++) sLoud += (pairs[i][0] != 0) + (pairs[i][1] != 0); }

void Play(const std::string& path)
{
    Bink* movie = BinkOpen(path.c_str(), 0);
    if (!movie) return Fault(path, "does not open");
    const Head& head = *(const Head*)movie;
    const U32 width = head.width, height = head.height;
    BinkSetVolume(movie, 0, 32768);
    std::vector<U8> image(((width + 3) & ~3) * ((height + 3) & ~3) * 4);
    sLoud = 0;
    long long start = gRetraces;
    double latest = 0, apart = 0;
    int missing = 0, missingBefore = 0;
    for (;;) {
        BinkDoFrame(movie);
        if (BinkCopyToBuffer(movie, image.data(), head.width * 4, head.height, 0, 0, 5)) Fault(path, "no picture");
        MovieProgress now = Movies__Progress();
        double frameTime = (now.frame - 1.0) * head.rateDiv / head.rate, time = (double)(gRetraces - start) * kTicksPerRetrace / kTicksPerSecond;
        latest = std::max(latest, fabs(time - frameTime));
        apart = std::max(apart, fabs(now.soundPairs / 32000.0 - frameTime));
        VIWaitForRetrace();             // the end of the picture
        if (head.frameNum == head.frames) break;
        if (Movies__Progress().soundMissing != missing) {       // it may only end before the picture does
            missing = Movies__Progress().soundMissing;
        } else if (missing) missingBefore = missing;
        BinkNextFrame(movie);
        while (BinkWait(movie)) {}
    }
    MovieProgress end = Movies__Progress();
    BinkClose(movie);
    if (end.frame != end.frames) Fault(path, "%d of %d frames", end.frame, end.frames);
    if (end.damaged) Fault(path, "%d frames are damaged", end.damaged);
    if (missingBefore) Fault(path, "the sound has a hole of %.1f ms", missingBefore / 32.0);
    if (latest > 0.0168) Fault(path, "a frame was %.1f ms from its time", latest * 1000);
    if (apart > 0.0218) Fault(path, "sound and picture were %.1f ms apart", apart * 1000);       // a retrace and a tick
    printf("%s: %ux%u, %d frames, %lld retraces, at most %.1f ms from the time, sound at most %.1f ms from the picture, %lld samples are not 0, the last %.0f ms have none\n",
        path.c_str(), width, height, end.frames, gRetraces - start, latest * 1000, apart * 1000, sLoud, end.soundMissing / 32.0);
}

// ---- The console's library ----
enum { kFile = Console::kBlocks, kFileSize = 0x600000, kImage = kFile + kFileSize, kWords = Console::kBlocksEnd - 64 };

unsigned Call(const std::string& movie, const char* name, std::vector<unsigned> words)
{
    Console::CallInfo call = {};
    call.address = Console::Address(name);
    call.wordCount = words.size();
    std::copy(words.begin(), words.end(), call.words);
    Console::Run(call);
    if (call.error[0]) { Fault(movie, "%s on the console: %s", name, call.error); return 0; }
    return call.result[0];
}
unsigned Word(unsigned address) { const U8* p = Console::Memory(address); return (U32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

void Compare(const std::string& path, int frames)
{
    std::vector<char> data = Disc__Read(path);
    const U8* file = (const U8*)data.data();
    const U32 width = Little(file + 20), height = Little(file + 24), tracks = Little(file + 40);
    const U8* offsets = file + 44 + tracks * 12;
    auto offset = [&](int frame) { return Little(offsets + frame * 4) & ~1u; };
    frames = std::min<int>(frames, Little(file + 8));
    while (offset(frames) > kFileSize) frames--;

    MovieFormat format = { {}, (int)width, (int)height, Little(file + 36) };
    memcpy(format.signature, file, 4);
    unsigned kind = tracks ? Little(file + 44 + tracks * 4) : 0;
    format.soundRate = kind & 0xFFFF;
    format.soundIsDct = kind >> 28 & 1;
    format.soundChannels = !tracks ? 0 : kind & 0x20000000 ? 2 : 1;
    std::unique_ptr<MovieDecoder> decoder = MovieDecoder__Find()(format);
    if (!decoder) return Fault(path, "the decoder does not know the format");

    // The console's library turns every word of the file while it reads it. Here it gets the file in memory, so this is done for it.
    Console::ResetHeap();
    for (U32 at = 0; at < offset(frames); at += 4) {
        U8* word = Console::Memory(kFile + at);
        for (int i = 0; i < 4; i++) word[i] = file[at + 3 - i];
    }
    Call(path, "RADSetMemory", { Console::Address("MoviePlayer__BinkAlloc"), Console::Address("MoviePlayer__BinkFree") });
    unsigned theirs = Call(path, "BinkOpen", { kFile, 0x4000000 });
    if (!theirs) return Fault(path, "the console's library does not open it");
    unsigned track = tracks ? Call(path, "BinkAudioDecompressOpen", { kind & 0xFFFF, (unsigned)format.soundChannels, kind >> 28 & 1 }) : 0;
    Bink* ours = BinkOpen(path.c_str(), 0);
    std::vector<U8> image(width * height * 4);
    long long pixels = 0, samples = 0, off = 0;
    int worst = 0, badFrames = 0;
    for (int frame = 0; frame < frames; frame++) {
        BinkDoFrame(ours);
        BinkCopyToBuffer(ours, image.data(), width * 4, height, 0, 0, 5);
        BinkNextFrame(ours);
        Call(path, "BinkDoFrame", { theirs });
        Call(path, "BinkCopyToBuffer", { theirs, kImage, width * 4, height, 0, 0, 5 });
        Call(path, "BinkNextFrame", { theirs });
        if (sFaults) return;
        long long bad = 0;
        const U8* picture = Console::Memory(kImage);
        for (size_t i = 0; i < image.size(); i++) bad += image[i] != picture[i];
        pixels += bad;
        badFrames += bad != 0;

        const U8* packet = file + offset(frame);
        U32 size = tracks ? Little(packet) : 0;
        if (size < 4) continue;
        packet += 4;
        std::vector<float> sound;
        if (!decoder->DecodeSound(packet, size, &sound)) return Fault(path, "the sound of frame %d is damaged", frame + 1);
        U32 left = Little(packet) / 2, at = 0, from = kFile + offset(frame) + 8;
        while (at < left) {
            Call(path, "BinkAudioDecompress", { track, kWords, kWords + 4, from, kWords + 8 });
            if (sFaults) return;
            const U8* out = Console::Memory(Word(kWords));
            U32 count = Word(kWords + 4) / 2;
            if (!count) return Fault(path, "the console's library gives no sound in frame %d", frame + 1);
            from = Word(kWords + 8);
            for (U32 i = 0; i < count && at < left; i++, at++) {
                int sample = std::clamp((int)lrintf(sound[at] * 32768), -32768, 32767), difference = abs(sample - (S16)(out[i * 2] << 8 | out[i * 2 + 1]));
                worst = std::max(worst, difference);
                off += difference > 2;
                samples++;
            }
        }
    }
    BinkClose(ours);
    if (badFrames) Fault(path, "%lld bytes in %d of %d pictures are not the console's", pixels, badFrames, frames);
    // Where the sound is too loud for 16 bits the console cuts it before it fades one block into the next, and libavcodec does not: single samples differ there.
    if (off * 1000 > samples) Fault(path, "%lld of %lld samples differ by more than 2 from the console's, the worst by %d", off, samples, worst);
    printf("%s: %d pictures and %lld samples as on the console, %lld samples off by more than 2, the worst by %d\n", path.c_str(), frames, samples, off, worst);
}
}

int main(int argc, char** argv)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    std::string only;
    bool list = false;
    const char *program = 0, *symbols = 0;
    int frames = 0;
    for (int i = 2; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--console" && i + 3 < argc) { program = argv[++i]; symbols = argv[++i]; frames = atoi(argv[++i]); }
        else if (a == "--only" && i + 1 < argc) only = argv[++i];
        else if (a == "--list") list = true;
        else argc = 0;
    }
    if (argc < 2) { fprintf(stderr, "usage: movie_test IMAGE [--console MAIN_DOL SYMBOLS FRAMES] [--only NAME] [--list]\n"); return 2; }
    Disc__Open(argv[1]);
    Movies__Use(MovieDecoder__Find());
    AIInit(0);                          // begins the ticks
    BinkSetSoundSystem(0, 0);
    Ai__AddSink(Listen);
    if (program && !Console::Open(program, symbols)) return 2;
    int count = 0;
    for (const std::string& name : Disc__Names()) {
        if (list && name.ends_with(".bik")) printf("%s\n", name.substr(name.rfind('/') + 1, name.size() - name.rfind('/') - 5).c_str());
        if (list) continue;
        if (!name.ends_with(".bik") || (!only.empty() && name.find("/" + only + ".") == std::string::npos)) continue;
        count++;
        if (program) Compare(name, frames);
        else Play(name);
    }
    if (list) { fflush(stdout); _exit(0); }
    if (!count) { printf("There is no such movie on the disc.\n"); sFaults++; }
    printf("%d movies, %d faults\n", count, sFaults);
    fflush(stdout);
    _exit(sFaults != 0);
}
