// Two tests of the converters. 1: every chunk of every database on the disc is converted and put back into the layout of the console, which has to
// give the bytes of the disc again, and every link has to lead to the same thing. 2: the chunks of the running game, after its loaders and some frames, against a memory image of the reference.
#include "game/functions.h"
#include "game/files.h"
#include "game/random.h"
#include "port/chunk_converter.h"
#include "disc_chunks.h"
#include "data/chunk_converter.h"
#include "data/chunk_layouts.h"
#include "data/cell.h"
#include "clib/rand.h"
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
bool DiscChunks__Read(const std::string& name, const std::vector<char>& file, const std::function<void(const DiscChunk&)>& use)
{
    size_t size = file.size(), at = 0;
    auto good = [&](size_t from, size_t bytes) { return from <= size && bytes <= size - from; };
    if (!good(0, sizeof(DatabaseHeader))) return false;
    at = strtoul(std::string(file.data(), 8).c_str(), 0, 10);           // a text can be in front
    if (!good(at, sizeof(DatabaseHeader))) return false;
    DatabaseHeader header;
    memcpy(&header, &file[at], sizeof(header));
    if (memcmp(header.magic, "DB", 3) && memcmp(header.magic, "GCN", 4)) return false;
    bool swap = header.version != 0x100;
    auto w32 = [&](U32 v) { return swap ? __builtin_bswap32(v) : v; };
    auto w16 = [&](U16 v) { return swap ? __builtin_bswap16(v) : v; };
    if (w32(header.version) != 0x100) return false;
    at += sizeof(header);
    for (U32 left = w32(header.chunkCount); left; left--) {
        enum { kSmallest = 0xA };           // of a head
        DatabaseChunk head;
        if (!good(at, kSmallest)) return false;
        memcpy(&head, &file[at], kSmallest);
        int flags = w16(head.flags);
        at += flags & kChunkAligned ? (flags & kChunkNamed ? 0x40 : 0x20) : (flags & kChunkNamed ? 0x2A : 0xA);
        DiscChunk chunk = { name, w16(head.type), at < size ? &file[at] : 0, w32(head.size) };
        if (!good(at, chunk.size)) return false;
        use(chunk);
        at += chunk.size;
    }
    return true;
}
bool DiscChunks__ReadAll(const std::function<void(const DiscChunk&)>& use)
{
    bool good = true;
    for (const std::string& name : Disc__Names()) {
        std::string ext = name.size() > 4 ? name.substr(name.size() - 4) : "";
        if (ext != ".dbu" && ext != ".dbl" && ext != ".cut" && ext != ".dba") continue;
        std::vector<char> file = Disc__Read(name);
        std::string fault = Database__FindFault(file.data(), file.size());
        if (DiscChunks__Read(name, file, use) && fault.empty()) continue;
        printf("%s is not a whole database: %s\n", name.c_str(), fault.c_str());
        good = false;
    }
    return good;
}

namespace {
// Puts a converted chunk back into the layout of the console, link by link, and compares it with the chunk of the disc.
class WayBack {
public:
    WayBack(const DiscChunk& chunk, const ConvertedChunk& here) : disc(chunk), here(here), claimed(chunk.size)
    {
        little = chunk.type == kChunkAiScript || chunk.type == kChunkAnimScript || chunk.type == kChunkKeyCurves || chunk.type == kChunkAnimations || (chunk.type >= 0x280 && chunk.type <= 0x283);
        for (const ChunkRun& r : here.runs) byPlace.insert({ r.from, &r });
        for (const ChunkRun& r : here.runs) {
            if (r.members) Structure(r);
            else if (r.size) Array(r);
            else Links(r);
        }
        if (chunk.type == 0x280) Layers(0, 0x80);
        if (chunk.type == 0x281) Layers(4, 0xA0);
        for (U32 k = 0; k < chunk.size; k++) if (!claimed[k]) { filler++; if (disc.data[k] && (U8)disc.data[k] != 0xEE) left++; }
    }
    int wrong = 0;              // values and links that do not come back
    std::string first;          // of them
    int links = 0;
    int left = 0;               // bytes that no run has and that are not filler (0 or 0xEE)
    int filler = 0;
    std::string unknown;        // the first member without a name that holds something although it is copied as single bytes: it may be a number that has to be swapped

private:
    // How the console counts a link
    enum Base { kNumber, kNothing, kChunk, kRecord, kOuter, kSelf };
    U32 Word(U32 at) const { U32 v; memcpy(&v, disc.data + at, 4); return little ? v : __builtin_bswap32(v); }
    template <class T> T Here(U32 at) const { T v; memcpy(&v, &here.data[at], sizeof(T)); return v; }
    void Claim(U32 from, int bytes) { for (int k = 0; k < bytes; k++) claimed[from + k] = 1; }
    void Bad(const char* what, U32 from)
    {
        char text[128];
        snprintf(text, sizeof(text), "%s at %#x does not come back", what, from);
        if (!wrong++) first = text;
    }
    void Value(U32 from, U32 to, int bytes, const char* what)
    {
        char back[4];
        for (int k = 0; k < bytes; k++) back[k] = here.data[to + (little ? k : bytes - 1 - k)];
        if (memcmp(back, disc.data + from, bytes)) Bad(what, from);
        Claim(from, bytes);
    }
    // Whether what lay at `from` in the chunk is at `to` now.
    bool Moved(U32 from, long long to) const
    {
        auto next = byPlace.upper_bound(from);
        if (next == byPlace.begin()) return false;
        U32 start = std::prev(next)->first;
        for (auto it = byPlace.lower_bound(start); it != next; ++it) {
            const ChunkRun& r = *it->second;
            if (from == start ? to == r.to : !r.members && r.size && from - start < r.size * r.count && to == r.to + (from - start)) return true;
        }
        return false;
    }
    bool Empty(U32 from) const { return !byPlace.count(from); }
    void Link(U32 from, long long to, Base base, U32 record, U32 toRecord, U32 at, const char* what)
    {
        U32 v = Word(from);
        Claim(from, 4);
        if (base == kNothing) return;           // a link to an array without elements
        if (base == kNumber || (!v && !to) || (v == 0xFFFFFFFF && to == -1)) {
            if (to != (int)v) Bad(what, from);
            return;
        }
        links++;
        U32 target = base == kChunk ? v : base == kSelf ? from + v + 1 : base == kRecord ? record + v : outer + v;
        long long place = base == kChunk ? to : base == kSelf ? at + to + 1 : base == kRecord ? toRecord + to : toOuter + to;
        // An array without elements leaves nothing that could be compared.
        if (!Moved(target, place) && !(target <= disc.size && Empty(target) && place >= 0 && place <= (long long)here.data.size())) Bad(what, from);
    }
    Base BaseOf(const ChunkRun& r, const std::string& m) const
    {
        auto one = [&](std::initializer_list<const char*> names) { for (const char* n : names) if (m == n) return true; return false; };
        switch (disc.type) {
        case kChunkModels22: case kChunkModels23:
            if (r.members == FileLayout<Model>::kMembers) {
                const Model model = Here<Model>(r.to);
                if ((m == "batches" && !model.batchCount) || (m == "positions" && !model.positionCount) || (m == "colorSets" && !model.colorSetCount) || (m == "normals" && !model.normalCount) ||
                    (m == "texCoords" && !model.texCoordCount && !(model.flags & kModelSkinned))) return kNothing;
            }
            if (r.members == FileLayout<Model>::kMembers) return one({ "positions", "normals", "texCoords", "batches", "colorSets" }) ? kRecord : kNumber;
            if (r.members == FileLayout<ModelBatch>::kMembers) return m == "next" ? kRecord : kNumber;
            if (r.members == FileLayout<ClothDef>::kMembers) return m == "textures" ? kNumber : (m == "links" && !Here<ClothDef>(r.to).linkCount) || (m == "points" && !Here<ClothDef>(r.to).pointCount) ? kNothing : kRecord;
            if (r.members == FileLayout<ClothMesh>::kMembers) return m == "material" ? kNumber : kOuter;
            return kNumber;
        case kChunkInstances: return m == "info" ? kRecord : kNumber;
        case kChunkSceneTree: return one({ "child", "next", "parent" }) ? kChunk : kNumber;
        case kChunkTextures: case kChunkTextures86: case kChunkAnimatedTexture: return one({ "mips", "data", "tlut" }) ? kChunk : kNumber;
        case kChunkAnimations: return kSelf;
        case kChunkSoundBank: return r.members == FileLayout<SoundBankSample>::kMembers ? kNumber : kSelf;
        case kChunkAiScript: case kChunkAnimScript:
            if ((one({ "strings", "stringText" }) && !Here<ts_Script>(0).stringCount) || (m == "vars" && !Here<ts_Script>(0).varCount) || (m == "imports" && !Here<ts_Script>(0).importCount)) return kNothing;
            return one({ "labels", "labelText" }) ? kNumber : kChunk;
        case 0x281:
            if (m == "boxes" && !Here<StaticBoxNode>(r.to).count) return kNothing;
            return r.members == FileLayout<StaticBoxNode>::kMembers ? kRecord : kNumber;
        default: return kNumber;
        }
    }
    // Bytes that were looked at: a sound's 0xFFFF, a cloth's 0x11 and a swoosh generator's 0xFF, the same in every record.
    void Unknown(const ChunkRun& r)
    {
        if (r.members == FileLayout<SoundDef>::kMembers || r.members == FileLayout<ClothDef>::kMembers || r.members == FileLayout<SwooshGeneratorDef>::kMembers) return;
        for (const FileMember* m = r.members; m->name; m++) {
            if (!strstr(m->name, "unk_") || m->fromSize != 1 || m->count == 1) continue;
            for (int k = 0; k < m->count; k++) if (disc.data[r.from + m->from + k] && unknown.empty()) unknown = std::string(m->name) + " at " + std::to_string(m->from) + " of " + std::to_string(r.size) + " bytes";
        }
    }
    void Structure(const ChunkRun& r)
    {
        Unknown(r);
        if (r.members == FileLayout<Model>::kMembers || r.members == FileLayout<ClothDef>::kMembers || r.members == FileLayout<TerrainPartHeader>::kMembers) { outer = r.from; toOuter = r.to; }
        for (const FileMember* m = r.members; m->name; m++) for (int k = 0; k < m->count; k++) {
            U32 from = r.from + m->from + k * m->fromSize, to = r.to + m->to + k * m->toSize;
            if (!strcmp(m->name, "colorCount") && Word(from) == 256) { Claim(from, 4); continue; }           // can stand for any number
            bool part = !strcmp(m->name, "partOffset"), bank = !strcmp(m->name, "sampleBase");
            if (m->fromSize != m->toSize) Link(from, Here<long long>(to), BaseOf(r, m->name), r.from, r.to, to, m->name);
            else if (part || bank) Link(from, Here<int>(to), part && !Here<TextureSetFile>(0).partCount ? kNothing : kChunk, 0, 0, to, m->name);
            else Value(from, to, m->fromSize, m->name);
        }
    }
    void Array(const ChunkRun& r)
    {
        if (r.size == 1) {
            if (memcmp(&here.data[r.to], disc.data + r.from, r.count)) Bad("an array of bytes", r.from);
            Claim(r.from, r.count);
            return;
        }
        bool layers = (disc.type == 0x280 && !r.from) || (disc.type == 0x281 && !r.from);
        for (U32 k = 0; k < r.count; k++) {
            U32 from = r.from + k * r.size;
            if (layers && Word(from) && (disc.type == 0x280 || (k >= 1 && k <= 32))) { Claim(from, 4); continue; }        // see Layers
            Value(from, r.to + k * r.size, r.size, "an array");
        }
    }
    void Links(const ChunkRun& r)
    {
        if (r.from == 4 && r.to == offsetof(DatabaseTable, stride) && (Here<U16>(2) & kTableRecords)) {       // the distance between the records
            U32 count = Here<U16>(0), last = 0, toLast = 0;
            for (const ChunkRun& q : here.runs) if (q.members && q.members != FileLayout<InstanceInfo>::kMembers) last = q.from, toLast = q.to;
            U32 head = Here<U16>(2) & kTableAligned ? 16 : 8;
            if (count && (head + (count - 1) * Word(4) != last || sizeof(DatabaseTable) + (count - 1) * Here<U32>(r.to) != toLast)) Bad("the distance between the records", 4);
            Claim(4, 4);
            return;
        }
        for (U32 k = 0; k < r.count; k++) {
            U32 to = r.to + 8 * k;
            Base base = disc.type == kChunkAnimations || disc.type == kChunkSoundBank ? kSelf : r.from != 4 && (disc.type == kChunkModels22 || disc.type == kChunkModels23 || disc.type == 0x280) ? kOuter : kChunk;
            if (base == kOuter && disc.type != 0x280 && !Here<U32>(toOuter + offsetof(Model, colorCount))) base = kNothing;      // sets without colours
            Link(r.from + 4 * k, Here<long long>(to), base, 0, 0, to, "a table of links");
        }
    }
    // The sizes of the 32 layers differ, but each layer has to begin where the one in front of it ends.
    void Layers(U32 sizes, U32 head)
    {
        U32 from = head, to = head;
        for (int i = 0; i < 32; i++) {
            U32 bytes = Word(sizes + 4 * i), now = Here<U32>(sizes + 4 * i);
            if (!bytes != !now || (bytes && !Moved(from, to))) Bad("a layer", sizes + 4 * i);
            from += bytes;
            to += now;
        }
        if (to != here.data.size()) Bad("the size of all layers", sizes);
    }

    const DiscChunk& disc;
    const ConvertedChunk& here;
    std::multimap<U32, const ChunkRun*> byPlace;
    std::vector<char> claimed;
    bool little;
    U32 outer = 0, toOuter = 0;         // the model, cloth or part of the terrain that the runs belong to
};
}

std::string DiscChunks__Difference(const DiscChunk& chunk, const ConvertedChunk& here) { return WayBack(chunk, here).first; }

bool DiscChunks__Test()
{
    struct Sum { long long chunks, bytes, here, links, filler, wrong, left, faults; };
    std::map<int, Sum> sums;
    std::map<int, U32> items;           // of each type, in the file so far
    std::string file;
    long long uses = 0, wrongUses = 0, unknown = 0;
    bool good = DiscChunks__ReadAll([&](const DiscChunk& chunk) {
        if (chunk.type == kChunkDatabase || chunk.file != file) items.clear();
        file = chunk.file;
        if (chunk.type == kChunkLevelSettings && chunk.file.ends_with(".cut")) return;           // read by nobody
        Sum& s = sums[chunk.type];
        std::vector<char> data(chunk.data, chunk.data + chunk.size);                             // of exact size: a read behind the end is reported
        ConvertedChunk here = Chunk__Convert(chunk.type, data.data(), data.size());
        s.chunks++;
        s.bytes += chunk.size;
        if (!here.fault.empty()) {
            if (s.faults++ < 5) printf("%s, chunk %#x: %s\n", chunk.file.c_str(), chunk.type, here.fault.c_str());
            return;
        }
        // The numbers of items in other chunks. Those of the level's materials are checked when the levels run.
        for (const ChunkUse& use : here.uses) {
            if (!items.count(use.type)) continue;
            uses++;
            if (use.number < items[use.type]) continue;
            if (wrongUses++ < 10) printf("%s, chunk %#x at %#x: item %u of %u in chunk %#x\n", chunk.file.c_str(), chunk.type, use.at, use.number, items[use.type], use.type);
        }
        const DatabaseTable* table = (const DatabaseTable*)here.data.data();
        if (chunk.type == kChunkTextures || chunk.type == kChunkTextures86) items[kChunkTextures] = ((const TextureSetFile*)table)->count;
        else if (chunk.type == kChunkModels22 || chunk.type == kChunkModels23) items[kChunkModels22] = table->count;
        else if (chunk.type == kChunkInstances || chunk.type == kChunkMaterials || chunk.type == kChunkParticles) items[chunk.type] = table->count;
        else if (chunk.type == kChunkSceneTree) {
            U32& children = items[kChunkSceneTree] = 0;
            for (long long at = (PointerBits)((const SceneNode*)table)->child; at != -1; at = (PointerBits)((const SceneNode*)&here.data[at])->next) children++;
        }
        WayBack back(chunk, here);
        if (back.wrong && s.wrong < 5) printf("%s, chunk %#x: %s\n", chunk.file.c_str(), chunk.type, back.first.c_str());
        if (!back.unknown.empty() && unknown++ < 5) printf("%s, chunk %#x: %s is not 0. Find out what it is and give it its type in include/game.\n", chunk.file.c_str(), chunk.type, back.unknown.c_str());
        s.here += here.data.size();
        s.links += back.links;
        s.filler += back.filler;
        s.wrong += back.wrong;
        s.left += back.left;
    });
    printf("type  chunks  bytes on the disc  bytes here  links  bytes of filler  values that do not come back  bytes nobody knows  faults\n");
    Sum all = {};
    for (auto& e : sums) {
        const Sum& s = e.second;
        printf("%#x %lld %lld %lld %lld %lld %lld %lld %lld\n", e.first, s.chunks, s.bytes, s.here, s.links, s.filler, s.wrong, s.left, s.faults);
        all.chunks += s.chunks; all.links += s.links; all.wrong += s.wrong; all.left += s.left; all.faults += s.faults;
    }
    printf("%lld times a chunk names items of others in its file, %lld times one that is not there\n", uses, wrongUses);
    good = good && !wrongUses && !unknown && all.chunks == 11645 && !all.wrong && !all.left && !all.faults;
    printf("%lld chunks there and back, %lld links: %lld faults, %lld values do not come back, %lld bytes are unknown: %s\n",
        all.chunks, all.links, all.faults, all.wrong, all.left, good ? "good" : "BAD");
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
    // The runs of a record by their places in the chunk
    typedef std::multimap<U32, const ChunkRun*> Places;
    std::map<const Record*, Places> places;
    for (const Record& r : records) for (const ChunkRun& run : r.source->runs) if (run.members || run.size) places[&r].insert({ run.from, &run });
    auto recordAt = [&](U32 a) -> const Record* {
        auto it = byAddress.upper_bound(a);
        if (it == byAddress.begin()) return 0;
        const Record* r = (--it)->second;
        return a - r->address < r->source->size ? r : 0;
    };
    // the address here of a place in the image
    auto translate = [&](U32 a) -> const char* {
        const Record* r = recordAt(a);
        if (!r) return 0;
        const Places& p = places[r];
        U32 at = a - r->address;
        auto next = p.upper_bound(at);
        if (next == p.begin()) return 0;
        for (auto it = p.lower_bound(std::prev(next)->first); it != next; ++it) {
            const ChunkRun& run = *it->second;
            if (at == run.from) return r->host + run.to;
            if (!run.members && at - run.from < run.size * run.count) return r->host + run.to + (at - run.from);
        }
        return 0;
    };
    // An array without elements begins where the next one does: then two places fit.
    auto fits = [&](U32 a, const char* here) {
        const Record* r = recordAt(a);
        if (!r) return false;
        auto range = places[r].equal_range(a - r->address);
        for (auto it = range.first; it != range.second; ++it) if (here == r->host + it->second->to) return true;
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
                if (run.members == FileLayout<ClothDef>::kMembers && ((!strcmp(m->name, "links") && !((const ClothDef*)(host - m->to))->linkCount) || (!strcmp(m->name, "points") && !((const ClothDef*)(host - m->to))->pointCount))) { s.unused++; continue; }
                if (!strcmp(m->name, "colorSets") && !((const Model*)(host - m->to))->colorSetCount) { s.unused++; continue; }
                if (want) { if (want == b || fits(a, b)) s.same++; else s.differ[std::string("*") + m->name]++; }
                else if (b) s.outside++;        // an object that was made while loading
                else s.differ[std::string("*") + m->name]++;
            }
        }
    }
    printf("records of the reference that were compared: %d, without a partner %d\n", (int)records.size(), missing);
    // What differs in a level that was just loaded, and has to: the game writes it, or its unit is another one here.
    const std::map<int, std::vector<std::string>> written = {
        { kChunkInstances, { "fileAnim.texture", "fileAnim.frameTime" } },      // the place of a pointer in the console
        { kChunkAnimatedTexture, { "current", "target.index" } },
        { kChunkAnimations, { "current" } },
        { 0x280, { "stamp", "array of 4" } },                                   // the last search, and the sizes of the layers
        { kChunkModels22, { "colorCount" } },                                   // here the true number for 256
        { kChunkModels23, { "colorCount" } },
    };
    int bad = missing || records.empty();
    for (auto& e : sums) {
        Sum& s = e.second;
        printf("%#x chunks %d values %lld equal %lld close %lld cells and shared places %lld | pointers %lld same place %lld to other objects %lld unused %lld |", e.first, s.chunks, s.values, s.equal, s.close, s.cells, s.pointers, s.same, s.outside, s.unused);
        auto known = written.find(e.first);
        for (auto& d : s.differ) {
            printf(" %s:%d", d.first.c_str(), d.second);
            if (known == written.end() || std::find(known->second.begin(), known->second.end(), d.first) == known->second.end()) bad++;
        }
        printf("\n");
    }
    printf("chunks in memory: %d compared with the reference, %s\n", (int)records.size(), bad ? "BAD" : "good");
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
