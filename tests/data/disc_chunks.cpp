// Two tests of the converters. 1: every chunk of every database on the disc is converted and put back into the layout of the console, which has to
// give the bytes of the disc again. 2: the chunks of the running game, after its loaders and some frames, against a memory image of the reference.
#include "game/functions.h"
#include "game/files.h"
#include "game/random.h"
#include "game/model.h"
#include "port/chunk_converter.h"
#include "port/file_layout.h"
#include "disc_chunks.h"
#include "data/cell.h"
#include "libc/rand.h"
#include "sdk/dvd.h"
#include "sdk/vi.h"
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

static U32 Big32(const void* p) { U32 v; memcpy(&v, p, 4); return __builtin_bswap32(v); }
static U16 Big16(const void* p) { U16 v; memcpy(&v, p, 2); return __builtin_bswap16(v); }

struct Converted {
    std::string file;
    int type;
    U32 size;
    std::vector<ChunkRun> runs;
};
static std::vector<Converted> sConverted;
static void Keep(DatabaseChunk* chunk, const char* data, const ChunkRun* runs, int count)
{
    Converted c;
    c.file = gDBFileMgr.currentFile ? gDBFileMgr.currentFile->name : "";
    c.type = chunk->type;
    c.size = chunk->size;
    c.runs.assign(runs, runs + count);
    sConverted.push_back(c);
}
void DiscChunks__Watch() { gChunkConverted = Keep; }

// ---- 1 ----
bool DiscChunks__Test()
{
    std::map<int, std::vector<long long>> stats;       // chunks, bytes, claimed, wrong, pointers, bytes here
    for (const std::string& name : Disc__Names()) {
        std::string ext = name.size() > 4 ? name.substr(name.size() - 4) : "";
        if (ext != ".dbu" && ext != ".dbl" && ext != ".cut" && ext != ".dba") continue;
        std::vector<char> file = Disc__Read(name);
        char prefixText[9] = {};
        memcpy(prefixText, file.data(), 8);
        U32 at = atoi(prefixText) + 0x10;
        bool swap = *(U32*)&file[at] != 0x100;
        auto w32 = [&](U32 a) { U32 v = *(U32*)&file[a]; return swap ? __builtin_bswap32(v) : v; };
        auto w16 = [&](U32 a) { U16 v = *(U16*)&file[a]; return swap ? __builtin_bswap16(v) : v; };
        int count = w32(at + 8);
        at += 0x10;
        for (int i = 0; i < count; i++) {
            DatabaseChunk chunk;
            memset(&chunk, 0, sizeof chunk);
            chunk.type = w16(at);
            chunk.flags = w16(at + 2);
            chunk.size = w32(at + 4);
            U32 size = chunk.size;
            at += chunk.flags & kChunkAligned ? (chunk.flags & kChunkNamed ? 0x40 : 0x20) : (chunk.flags & kChunkNamed ? 0x2A : 0xA);
            std::vector<char> data(file.begin() + at, file.begin() + at + size);      // of exact size: a read behind the end is reported
            at += size;
            if (chunk.type == kChunkLevelSettings && ext == ".cut") continue;           // read by nobody
            sConverted.clear();
            DatabaseFile owner;
            owner.blocks = 0;
            DBFileMgr& mgr = gDBFileMgr;
            DatabaseFile* current = mgr.currentFile;
            mgr.currentFile = 0;
            gChunkConverted = Keep;
            char* host = Chunk__ToHost(&owner, &chunk, data.data());
            mgr.currentFile = current;
            std::vector<long long>& s = stats[chunk.type];
            s.resize(6);
            bool little = chunk.type == 0x25 || chunk.type == 0x26 || chunk.type == 0x92 || chunk.type == 0x100 || (chunk.type >= 0x280 && chunk.type <= 0x283);
            std::vector<char> claimed(size);
            auto check = [&](U32 from, const char* value, int fromSize) {
                char back[4];
                for (int k = 0; k < fromSize; k++) back[k] = value[little || fromSize == 1 ? k : fromSize - 1 - k];
                if (memcmp(back, &data[from], fromSize)) s[3]++;
                for (int k = 0; k < fromSize; k++) claimed[from + k] = 1;
            };
            for (const ChunkRun& r : sConverted[0].runs) {
                if (!r.members && !r.size) for (U32 k = 0; k < 4 * r.count; k++) claimed[r.from + k] = 1;
                else if (!r.members) for (U32 k = 0; k < r.count; k++) check(r.from + k * r.size, host + r.to + k * r.size, r.size);
                else for (const FileMember* m = r.members; m->name; m++) for (int k = 0; k < m->count; k++) {
                    if (m->fromSize != m->toSize) { for (int b = 0; b < 4; b++) claimed[r.from + m->from + k * 4 + b] = 1; s[4]++; continue; }
                    check(r.from + m->from + k * m->fromSize, host + r.to + m->to + k * m->toSize, m->fromSize);
                }
            }
            s[0]++; s[1] += size; s[5] += chunk.size;
            for (U32 k = 0; k < size; k++) if (!claimed[k] && data[k] && (U8)data[k] != 0xEE) s[2]++;
            Chunk__FreeBlocks(&owner);
        }
    }
    printf("type  chunks  bytes on the disc  bytes here  values that do not come back  pointers  bytes left out that are not 0 or EE\n");
    for (auto& e : stats) printf("%#x %lld %lld %lld %lld %lld %lld\n", e.first, e.second[0], e.second[1], e.second[5], e.second[3], e.second[4], e.second[2]);
    sConverted.clear();
    long long chunks = 0, wrong = 0, left = 0;
    for (auto& e : stats) { chunks += e.second[0]; wrong += e.second[3]; left += e.second[2]; }
    // Known: 208 values that have to change (layer sizes, part offsets, sample bases) and the bytes of members that nobody has named.
    bool good = chunks == 11645 && wrong <= 208 && left <= 8718;
    printf("%lld chunks, %lld values do not come back (208 are known), %lld bytes are left out (8718 are known): %s\n", chunks, wrong, left, good ? "good" : "BAD");
    return good;
}

// ---- 2 ----
static std::vector<U8> sImage;
static const U8* Ref(U32 a) { return &sImage[a - 0x7E000000u]; }
static bool IsRef(U32 a) { return a >= 0x7E000000u && a < 0x81800000u; }
struct Record { std::string file; int type, index; U32 address; const char* host; const Converted* source; };
static std::string Lower(const char* s) { std::string r = s; for (char& c : r) c = tolower(c); return r; }

void DiscChunks__Compare(const char* image)
{
    FILE* f = fopen(image, "rb");
    sImage.resize(0x3800000);
    fread(sImage.data(), 1, sImage.size(), f);
    fclose(f);
    // the chunks that were converted, by file, type and number
    std::map<std::pair<std::string, int>, std::vector<const Converted*>> sources;
    for (const Converted& c : sConverted) sources[{Lower(c.file.c_str()), c.type}].push_back(&c);
    std::map<std::pair<std::string, int>, std::vector<const char*>> here;
    for (DatabaseObjectEntry* e = gDatabase.objects.head; e; e = e->next)
        if (e->kind == kObjectDatabaseFile)
            for (DatabaseRecord* r = e->records.head; r; r = r->next) here[{Lower(((DatabaseFile*)e->object)->name), r->type}].push_back(r->data);
    std::vector<Record> records;
    std::map<std::pair<std::string, int>, int> seen;
    int missing = 0;
    for (U32 e = Big32(Ref(0x803D6D58 + 0x10)); e; e = Big32(Ref(e))) {
        if (Big16(Ref(e + 8)) != kObjectDatabaseFile) continue;
        std::string name = Lower((const char*)Ref(Big32(Ref(e + 4)) + 0x11));
        for (U32 r = Big32(Ref(e + 0xC)); r; r = Big32(Ref(r))) {
            std::pair<std::string, int> key(name, Big16(Ref(r + 8)));
            int i = seen[key]++;
            if (key.second == kRecordName || key.second == kChunkTextures || key.second == kChunkTextures86 || key.second == kChunkSoundBank) continue;
            if (!here.count(key) || i >= (int)here[key].size() || !sources.count(key)) { missing++; continue; }
            const std::vector<const Converted*>& s = sources[key];
            if (s.size() != here[key].size()) { missing++; continue; }
            Record rec = { name, key.second, i, Big32(Ref(r + 4)), here[key][i], s[s.size() - 1 - i] };
            records.push_back(rec);
        }
    }
    std::map<U32, const Record*> byAddress;
    for (const Record& r : records) byAddress[r.address] = &r;
    // the address here of a place in the image
    auto translate = [&](U32 a) -> const char* {
        auto it = byAddress.upper_bound(a);
        if (it == byAddress.begin()) return 0;
        const Record* r = (--it)->second;
        U32 at = a - r->address;
        if (at >= r->source->size) return 0;
        const ChunkRun* best = 0;
        for (const ChunkRun& run : r->source->runs) {
            if (!run.members && !run.size) continue;
            U32 bytes = run.members ? run.size : run.size * run.count;
            if (at >= run.from && at < run.from + bytes && (!best || run.from >= best->from)) best = &run;
            if (!bytes && at == run.from && !best) best = &run;
        }
        if (!best) return 0;
        if (best->members) return at == best->from ? r->host + best->to : 0;
        return r->host + best->to + (at - best->from);
    };
    // An array without elements begins where the next one does: then two places fit.
    auto fits = [&](U32 a, const char* here) {
        const char* want = translate(a);
        if (want == here) return true;
        for (const Record& r : records)
            if (a - r.address < r.source->size)
                for (const ChunkRun& run : r.source->runs)
                    if (run.from == a - r.address && here == r.host + run.to) return true;
        return false;
    };
    struct Sum { int chunks = 0; long long values = 0, equal = 0, close = 0, pointers = 0, same = 0, outside = 0, cells = 0, unused = 0; std::map<std::string, int> differ; };
    std::map<int, Sum> sums;
    for (const Record& r : records) {
        Sum& s = sums[r.type];
        s.chunks++;
        auto value = [&](U32 from, const char* host, int size, const std::string& name) {
            const U8* p = Ref(r.address + from);
            s.values++;
            U32 a = size == 1 ? *p : size == 2 ? Big16(p) : Big32(p), b = size == 1 ? *(U8*)host : size == 2 ? *(U16*)host : *(U32*)host;
            if (a == b) { s.equal++; return; }
            if (size == 4 && IsRef(a)) {        // a string in a cell of a script, or a pointer that shares its place with a number of the file
                const char* want = translate(a);
                if (r.type == kChunkAiScript || r.type == kChunkAnimScript) { if (want && ScriptCell__Pointer(b) == want) { s.cells++; return; } }
                else if (name == "index" || name == "nodeIndex") { char* pointer; memcpy(&pointer, host, 8); if (want ? pointer == want : pointer != 0) { s.cells++; return; } }
            }
            if (size == 4) { float x, y; memcpy(&x, &a, 4); memcpy(&y, &b, 4); if (fabsf(x) > 1e-20f && fabsf(x) < 1e20f && fabsf(x - y) <= 1e-5f * std::max(1.0f, fabsf(x))) { s.close++; return; } }
            s.differ[name]++;
        };
        for (const ChunkRun& run : r.source->runs) {
            if (!run.members && !run.size) continue;
            if (!run.members) { for (U32 k = 0; k < run.count; k++) value(run.from + k * run.size, r.host + run.to + k * run.size, run.size, "array of " + std::to_string(run.size)); continue; }
            for (const FileMember* m = run.members; m->name; m++) for (int k = 0; k < m->count; k++) {
                U32 from = run.from + m->from + k * m->fromSize;
                const char* host = r.host + run.to + m->to + k * m->toSize;
                if (m->fromSize == m->toSize) { value(from, host, m->fromSize, m->name); continue; }
                U32 a = Big32(Ref(r.address + from));
                const char* b = *(char* const*)host;
                s.pointers++;
                if (!IsRef(a)) { if ((U32)(PointerBits)b == a) s.same++; else s.differ[std::string("*") + m->name]++; continue; }
                const char* want = translate(a);
                if (want && want != b && !strcmp(m->name, "colors[0]")) {
                    static int n;
                    const Instance* in = (const Instance*)(host - m->to);
                    if (n++ < 3) {
                        U32 rm = Big32(Ref(r.address + run.from + 0x78));
                        printf("colors of %s, model %s with %d sets: reference %08X, sets", in->info->name, in->model->name, in->model->colorSetCount, a);
                        for (int q = 0; q < (int)in->model->colorSetCount; q++) printf(" %08X", Big32(Ref(Big32(Ref(rm + 0x9C)) + 4 * q)));
                        printf("; here %p, sets", b);
                        for (int q = 0; q < (int)in->model->colorSetCount; q++) printf(" %p", in->model->colorSets[q]);
                        printf("\n");
                    }
                }
                if (!strcmp(m->name, "colorSets") && !((const Model*)(host - m->to))->colorSetCount) { s.unused++; continue; }
                if (want) { if (want == b || fits(a, b)) s.same++; else s.differ[std::string("*") + m->name]++; }
                else if (b) s.outside++;        // an object that was made while loading
                else s.differ[std::string("*") + m->name]++;
            }
        }
    }
    printf("records of the reference that were compared: %d, without a partner %d\n", (int)records.size(), missing);
    for (auto& e : sums) {
        Sum& s = e.second;
        printf("%#x chunks %d values %lld equal %lld close %lld cells and shared places %lld | pointers %lld same place %lld to other objects %lld unused %lld |", e.first, s.chunks, s.values, s.equal, s.close, s.cells, s.pointers, s.same, s.outside, s.unused);
        for (auto& d : s.differ) printf(" %s:%d", d.first.c_str(), d.second);
        printf("\n");
    }
}

// The random numbers and the clock of the reference at a retrace.
void DiscChunks__Seeds(const char* image, int retrace)
{
    FILE* f = fopen(image, "rb");
    auto word = [&](U32 a) { U32 v; fseek(f, a - 0x7E000000u, SEEK_SET); fread(&v, 4, 1, f); return __builtin_bswap32(v); };
    *(U32*)&gRandom = word(0x80405F88);
    gRandNext = word(0x803A3DF4 + 0x58);
    fclose(f);
    gRetraces = retrace;
}
