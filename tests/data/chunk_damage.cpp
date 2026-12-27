// Gives the converter damaged chunks: some of each type from the disc, with changed bytes and words, cut off, with a lost sector, in the wrong byte
// order or under the wrong type. Each has to be refused with a message, or to be converted so that every link leads where the chunk says. The
// sanitizers find a wrong access, and a chunk that takes long fails too.
// The heads of a file are damaged in the same way.
//   chunk_damage IMAGE [ROUNDS [SEED]]          ROUNDS (default 400) for each of the chunks
#include "sdk/dvd.h"
#include "tests/data/disc_chunks.h"
#include <algorithm>
#include <chrono>
#include <map>
#include <random>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

namespace {
enum { kSamples = 6, kLargest = 200000, kSector = 2048, kTooLong = 3000 };      // milliseconds, with the sanitizers and on a busy computer

struct Sample {
    std::string file;
    int type;
    std::vector<char> data;
};

// Some chunks of each type, from the smallest to the largest that are not too large to be tried often.
std::vector<Sample> Samples()
{
    std::map<int, std::map<U32, Sample>> bySize;
    std::map<int, Sample> smallest;
    DiscChunks__ReadAll([&](const DiscChunk& c) {
        Sample& s = smallest[c.type];
        if (c.size && (s.data.empty() || c.size < s.data.size())) s = Sample{ c.file, c.type, std::vector<char>(c.data, c.data + c.size) };
        if (c.size && c.size <= kLargest && !bySize[c.type].count(c.size)) bySize[c.type][c.size] = Sample{ c.file, c.type, std::vector<char>(c.data, c.data + c.size) };
    });
    std::vector<Sample> all;
    for (auto& type : smallest) {
        std::vector<Sample> list;
        for (auto& e : bySize[type.first]) list.push_back(e.second);
        if (list.empty()) list.push_back(type.second);
        int n = std::min<int>(kSamples, list.size());
        for (int i = 0; i < n; i++) all.push_back(list[n == 1 ? 0 : i * (list.size() - 1) / (n - 1)]);
    }
    return all;
}

enum Damage { kBytes, kWord, kHeadWord, kHalf, kCut, kSectorLost, kSwapped, kType, kMoved, kDamages };
const char* const kNames[kDamages] = { "bytes", "a word", "a word at the start", "16 bits", "cut off", "a sector lost", "the other byte order", "the wrong type", "a part moved" };

void Spoil(Sample& s, Damage how, std::mt19937& random, const std::vector<int>& types)
{
    std::vector<char>& d = s.data;
    auto below = [&](U32 n) -> U32 { return n ? random() % n : 0; };
    U32 size = d.size();
    switch (how) {
    case kBytes:
        for (int n = 1 + below(8); n; n--) d[below(size)] = random();
        break;
    case kWord: case kHeadWord: {
        if (size < 4) break;
        U32 at = below(how == kWord ? size / 4 : std::min<U32>(size / 4, 64)) * 4, v;
        memcpy(&v, &d[at], 4);
        U32 big = __builtin_bswap32(v), interesting[] = { 0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, size, size - 4, below(size) & ~3, big + 4, big - 4, big + 1, below(256), 0x10000, 0x40000000, v ^ 1u << below(32), (U32)random() };
        v = interesting[below(sizeof(interesting) / sizeof(interesting[0]))];
        if (below(4)) v = __builtin_bswap32(v);
        memcpy(&d[at], &v, 4);
        break;
    }
    case kHalf: {
        if (size < 2) break;
        U16 interesting[] = { 0, 0xFFFF, 0x7FFF, 0x8000, 0x100, 0x1, (U16)random() }, v = interesting[below(7)];
        memcpy(&d[below(size / 2) * 2], &v, 2);
        break;
    }
    case kCut: d.resize(below(size)); break;
    case kSectorLost: {
        U32 at = below((size + kSector - 1) / kSector) * kSector;
        std::fill(d.begin() + at, d.begin() + std::min(size, at + kSector), below(2) ? 0 : 0xFF);
        break;
    }
    case kSwapped:
        for (U32 i = 0; i + 4 <= size; i += 4) std::swap(d[i], d[i + 3]), std::swap(d[i + 1], d[i + 2]);
        break;
    case kType: s.type = types[below(types.size())]; break;
    case kMoved: {
        U32 length = 1 + below(std::min<U32>(size, 256)), from = below(size - length + 1), to = below(size - length + 1);
        std::vector<char> part(d.begin() + from, d.begin() + from + length);
        std::copy(part.begin(), part.end(), d.begin() + to);
        break;
    }
    default: break;
    }
    d.shrink_to_fit();              // so that a read behind the end is reported
}
}

// Damages the heads of a small database file. Database__FindFault has to see it whenever the chunks cannot all be read. Returns the wrong ones.
int SpoilFiles(int rounds, U32 seed)
{
    std::string smallest;
    std::vector<char> file;
    for (const std::string& name : Disc__Names()) {
        if (!name.ends_with(".cut") && !name.ends_with(".dbl")) continue;
        std::vector<char> f = Disc__Read(name);
        if (file.empty() || f.size() < file.size()) file = f, smallest = name;
    }
    std::vector<U32> heads;             // places in the heads, those of the file and of its chunks
    U32 at = strtoul(std::string(file.data(), 8).c_str(), 0, 10);
    for (U32 k = 0; k < 8; k++) heads.push_back(k);
    for (U32 k = 0; k < sizeof(DatabaseHeader); k++) heads.push_back(at + k);
    DiscChunks__Read(smallest, file, [&](const DiscChunk& c) { for (int k = 0x40; k > 0x30; k--) heads.push_back(c.data - file.data() - k); });
    std::mt19937 random(seed);
    int refused = 0, wrong = 0;
    for (int i = 0; i < rounds; i++) {
        std::vector<char> f = file;
        const char values[] = { 0, 1, (char)0xFF, 0x7F, (char)0x80, '9', (char)random() };
        if (i % 4 == 0) f.resize(random() % f.size());
        else for (int n = 1 + random() % 3; n; n--) f[heads[random() % heads.size()]] = values[random() % sizeof(values)];
        f.shrink_to_fit();
        bool fault = !Database__FindFault(f.data(), f.size()).empty();
        refused += fault;
        // The function of the test reads the same file and is written apart from the other.
        if (fault == DiscChunks__Read(smallest, f, [](const DiscChunk&) {})) wrong++;
    }
    printf("%s with damaged heads: %d tries, %d refused, %d wrong\n", smallest.c_str(), rounds, refused, wrong);
    return wrong;
}

int main(int argc, char** argv)
{
    if (argc < 2) { fprintf(stderr, "usage: chunk_damage IMAGE [ROUNDS [SEED]]\n"); return 2; }
    int rounds = argc > 2 ? atoi(argv[2]) : 400;
    U32 seed = argc > 3 ? strtoul(argv[3], 0, 0) : 1;
    setvbuf(stdout, 0, _IOLBF, 0);
    Disc__Open(argv[1]);
    std::vector<Sample> samples = Samples();
    std::vector<int> types;
    for (const Sample& s : samples) if (types.empty() || types.back() != s.type) types.push_back(s.type);
    for (int type : { 0x20, 0x62, 0x91, 0x206, 0x282, 0x12345 }) types.push_back(type);         // the disc has none of these

    struct Sum { int tried, refused, wrong; double slowest; };
    std::map<int, Sum> sums;
    Sum all = {};
    for (size_t k = 0; k < samples.size(); k++) {
        const Sample& sample = samples[k];
        Sum& sum = sums[sample.type];
        std::mt19937 random(seed * 1000003 + k);
        for (int i = -1; i < rounds; i++) {
            Sample s = sample;
            Damage how = (Damage)(i < 0 ? 0 : i % kDamages);
            if (i >= 0) Spoil(s, how, random, types);
            auto start = std::chrono::steady_clock::now();
            ConvertedChunk here = Chunk__Convert(s.type, s.data.data(), s.data.size());
            double time = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            DiscChunk chunk = { s.file, s.type, s.data.data(), (U32)s.data.size() };
            bool refused = !here.fault.empty();
            std::string differ = refused ? "" : DiscChunks__Difference(chunk, here);
            bool bad = !differ.empty() || time > kTooLong || (i < 0 && refused) || (refused && !here.data.empty());
            sum.tried++;
            sum.refused += refused;
            sum.wrong += bad;
            sum.slowest = std::max(sum.slowest, time);
            if (bad && sum.wrong <= 3)
                printf("chunk %zu (%#x of %s, %zu bytes), round %d (%s): %.0f ms, %s\n", k, s.type, s.file.c_str(), s.data.size(), i, i < 0 ? "not damaged" : kNames[how], time,
                    refused ? here.fault.c_str() : differ.empty() ? "converted" : differ.c_str());
        }
    }
    printf("type  tried  refused  wrong  slowest in ms\n");
    for (auto& e : sums) {
        printf("%#x %d %d %d %.0f\n", e.first, e.second.tried, e.second.refused, e.second.wrong, e.second.slowest);
        all.tried += e.second.tried; all.refused += e.second.refused; all.wrong += e.second.wrong;
        all.slowest = std::max(all.slowest, e.second.slowest);
    }
    all.wrong += SpoilFiles(rounds * 25, seed);
    printf("%zu chunks of %zu types: %d tries, %d refused with a message, the others converted as they are; %d wrong, the slowest %.0f ms: %s\n",
        samples.size(), sums.size(), all.tried, all.refused, all.wrong, all.slowest, all.wrong ? "BAD" : "good");
    fflush(stdout);
    _exit(all.wrong ? 1 : 0);
}
