// Walks through the memory of the running game and a memory image of the reference at the same time (tests/state/README.md).
// It begins at the game's variables and follows each pointer on both sides. Where a pointer leads for the first time, the two places are taken
// as one object and compared; from then on every pointer to it has to lead to the same place in it on both sides. So no address and no size
// needs to be equal, only what the members say.
#include "game/functions.h"
#include "game/files.h"
#include "port/arena.h"
#include "port/chunk_converter.h"
#include "port/file_layout.h"
#include "port/script_cell.h"
#include "data/cell.h"
#include "data/heap.h"
#include "state_compare.h"
#include "state_rules.h"
#include <algorithm>
#include <deque>
#include <errno.h>
#include <link.h>
#include <math.h>
#include <set>
#include <unordered_set>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// Only there in a build with AddressSanitizer: the first byte of the range that may not be read, or 0.
extern "C" void* __asan_region_is_poisoned(void* begin, USize size) __attribute__((weak));

namespace {
// ---- The chunks of the disc files, as they were converted ----
struct Converted { std::string file; int type; U32 size; std::vector<ChunkRun> runs; };
std::vector<Converted> sConverted;
void Keep(DatabaseChunk* chunk, const char*, const ChunkRun* runs, int count)
{
    sConverted.push_back({ gDBFileMgr.currentFile ? gDBFileMgr.currentFile->name : "", chunk->type, (U32)chunk->size, std::vector<ChunkRun>(runs, runs + count) });
}
std::string Lower(const char* s) { std::string r = s; for (char& c : r) c = tolower(c); return r; }
// Whether a name fits a pattern in which * stands for any text.
bool Like(const char* pattern, const char* name)
{
    if (*pattern == '*') return Like(pattern + 1, name) || (*name && Like(pattern, name + 1));
    return *pattern == *name && (!*name || Like(pattern + 1, name + 1));
}
std::string Text(const char* format, ...)
{
    char s[600];
    va_list v;
    va_start(v, format);
    vsnprintf(s, sizeof s, format, v);
    va_end(v);
    return s;
}

// ---- The memory of the console ----
enum { kVirtualHeap = 0x7E000000u, kVirtualEnd = 0x7EC00000u, kMemory = 0x80000000u, kMemoryEnd = 0x81800000u,
    kText = 0x80003100u, kTextEnd = 0x80344A60u, kStaticEnd = 0x80417500u };
struct Block { U32 start = 0, size = 0; bool used = false; };
class Image {
public:
    bool Read(const char* path)
    {
        FILE* f = fopen(path, "rb");
        bytes.resize(kMemoryEnd - kVirtualHeap);
        bool good = f && fread(bytes.data(), 1, bytes.size(), f) == bytes.size();
        if (!good) fprintf(stderr, "%s is no memory image of the reference (%zu bytes are needed): %s.\n", path, bytes.size(), f ? "too short" : strerror(errno));
        if (f) fclose(f);
        return good;
    }
    // How far the decimals depend on the last digit (reference/spread.py): IMAGE.spread, which only some images have.
    bool ReadSpread(std::string path)
    {
        FILE* f = fopen(path.replace(path.rfind('.'), std::string::npos, ".spread").c_str(), "rb");
        U8 b[8];
        while (f && fread(b, 1, 8, f) == 8) {
            U32 address = (U32)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3], bits = (U32)b[4] << 24 | b[5] << 16 | b[6] << 8 | b[7];
            memcpy(&spread[address], &bits, 4);
        }
        return f && !fclose(f);
    }
    float Spread(U32 a) const { auto i = spread.find(a); return i == spread.end() ? 0 : i->second; }
    static bool Has(U32 a) { return (a >= kVirtualHeap && a < kVirtualEnd) || (a >= kMemory && a < kMemoryEnd); }
    const U8* At(U32 a) const { return &bytes[a - kVirtualHeap]; }
    U32 Number(U32 a, int size) const { const U8* p = At(a); U32 v = 0; while (size--) v = v << 8 | *p++; return v; }
    U32 Word(U32 a) const { return Number(a, 4); }
    // The blocks of a heap: a word with the size and the alignment, then the payload.
    void AddHeap(U32 heap)
    {
        std::set<U32> unused;
        for (U32 f = Word(heap); Has(f); f = Word(f + 4)) unused.insert(f);
        U32 a = Word(heap + 0x10), end = a + Word(heap + 0x14);
        while (a < end) {
            U32 head = Word(a), size = head & 0x7FFFFFF, align = 1u << (head >> 27), p = a + 4;
            p = (p + align - 1) & ~(align - 1);
            if (size & 0x4000000 || p + size > end) { printf("The heap of the image cannot be read from %08X on (word %08X).\n", a, head); break; }
            blocks[p] = { p, size, !unused.count(a) };
            a = p + size;
        }
    }
    Block BlockAt(U32 a) const
    {
        auto i = blocks.upper_bound(a);
        if (i == blocks.begin()) return Block();
        --i;
        return a - i->first < i->second.size || a == i->first ? i->second : Block();
    }
    std::map<U32, Block> blocks;
private:
    std::vector<U8> bytes;
    std::unordered_map<U32, float> spread;
};

// ---- Memory here ----
const char* sProgram;
const char* sProgramEnd;
int FindProgram(dl_phdr_info* info, size_t, void*)
{
    sProgram = (const char*)-1;
    for (int i = 0; i < info->dlpi_phnum; i++) {
        if (info->dlpi_phdr[i].p_type != PT_LOAD) continue;
        const char* from = (const char*)info->dlpi_addr + info->dlpi_phdr[i].p_vaddr;
        sProgram = std::min(sProgram, from);
        sProgramEnd = std::max(sProgramEnd, from + info->dlpi_phdr[i].p_memsz);
    }
    return 1;           // the first one is the program
}
bool InArena(const char* p) { return p >= gArena && p < gArena + kArenaSize; }
bool Readable(const char* p, USize size)
{
    if (p < sProgram || p + size > sProgramEnd) return false;
    return !__asan_region_is_poisoned || !__asan_region_is_poisoned((void*)p, size);
}
// Bytes from here to the end of the allocation, or 0 if nobody can say it.
USize RoomFrom(const char* p)
{
    if (!__asan_region_is_poisoned || !InArena(p)) return 0;
    char* end = (char*)__asan_region_is_poisoned((void*)p, gArena + kArenaSize - p);
    return end ? end - p : 0;
}
// The text at h, as far as it may be read; the string functions of the library stop the program there.
std::string TextHere(const char* h, int most)
{
    std::string s;
    while ((int)s.size() < most && Readable(h, 1) && *h) s += *h++;
    return s;
}
bool Same(const char* a, const char* b, U32 size)
{
    for (U32 i = 0; i < size; i++) if (a[i] != b[i]) return false;
    return true;
}
const char* CellTarget(U32 cell)
{
    if (cell >= kCellOutside && cell - kCellOutside < (U32)gOutsideCount) return (const char*)ScriptCell__Outside(cell);
    if (cell >= kCellHeap && cell - kCellHeap < kArenaSize) return gArena + (cell - kCellHeap);
    return 0;
}

// ---- The walk ----
struct Region { U32 there, size; const char* here; int type; U32 count; U32 only; std::string path, key; };
struct Frame { const Frame* up; const char* name; int index; const StateType* type; const Region* region; };       // where in an object
enum { kExamples = 8, kSpread = 3 };
struct Difference { U32 count = 0; double most = 0; struct Example { std::string path, there, here; U32 address; }; std::vector<Example> examples; };

class Walk {
public:
    Walk(const StateTable& table, const Image& image, bool writeUnset) : table(table), image(image), types(table.types), writeUnset(writeUnset)
    {
        for (const StateType& t : table.types) {
            if (Like("NodePool<*", t.name.c_str())) AddSingle(t.name.substr(9, t.name.size() - 10));
            for (const StateMember& m : t.members) for (const SkipRule& r : kSkipped)
                if (m.type && table.types[m.type].kind == StateType::kPointer && Fits(r.type, r.member, t, m)) single.insert(table.types[m.type].to);
        }
        for (int i = 0; i < 5; i++) { StateType t; t.kind = StateType::kInt; t.there = t.here = i; plain[i] = types.size(); types.push_back(t); }
    }
    void Run()
    {
        for (const StateVariable& v : table.variables) AddRegion(v.there, v.here, v.type, 1, 0, v.name, v.name);
        AddChunks();
        for (const StateVariable& v : table.variables) if (types[v.type].there == 0) emptyVariables++;
        while (!queue.empty() || !later.empty()) {
            if (queue.empty()) { Later l = later.front(); later.pop_front(); Follow(l.there, l.here, l.type, l.path, l.key, 0, true); continue; }
            Region r = regions[queue.front()];
            queue.pop_front();
            Frame top = { 0, 0, -1, 0, &r };
            U32 there = types[r.type].there, here = types[r.type].here;
            for (U32 i = 0; i < r.count; i++) {
                Frame f = { &top, 0, r.count > 1 ? (int)i : -1, 0, &r };
                only = r.only;
                Value(r.there + i * there, r.here + i * here, r.type, &f);
            }
        }
        for (const Untyped& u : untyped) {
            int fits = Fits(u.there, u.here, 0, 0);
            if (fits > 0) untypedGood++;
            else if (InArena(u.here) && !Readable(u.here, 1)) { stale++; staleKeys[u.key + " (freed here)"]++; }
            else if (fits < 0) Add(u.key, "place", u.path, Where(u.there), WhereHere(u.here), u.at);
            else { untypedOpen++; openKeys[u.key]++; auto i = pairs.insert({ u.there, u.here }); if (i.first->second != u.here) Add(u.key, "place", u.path, Text("%08X, also seen from another pointer", u.there), WhereHere(u.here), u.at); }
        }
    }

    std::map<std::pair<std::string, std::string>, Difference> differences;     // by member and kind
    std::map<std::string, int> openKeys, oddBlocks, staleKeys;
    U64 values = 0, equal = 0, close = 0, rounded = 0, pointers = 0, cells = 0, texts = 0, functions = 0, stale = 0, untypedGood = 0, untypedOpen = 0, tails = 0, unset = 0;
    // The bytes that nobody has written, from one run to the next.
    bool ReadUnset(const char* path)
    {
        FILE* f = fopen(path, "rb");
        U32 a[2];
        while (f && fread(a, 4, 2, f) == 2) for (U32 i = 0; i < a[1]; i++) unsetBytes.insert(a[0] + i);
        return f && !fclose(f);
    }
    bool WriteUnset(const char* path)
    {
        std::vector<U32> all(unsetBytes.begin(), unsetBytes.end());
        std::sort(all.begin(), all.end());
        FILE* f = fopen(path, "wb");
        for (size_t i = 0, n; f && i < all.size(); i += n) {
            for (n = 1; i + n < all.size() && all[i + n] == all[i] + n; n++) {}
            U32 a[2] = { all[i], (U32)n };
            fwrite(a, 4, 2, f);
        }
        return f && !fclose(f);
    }
    int emptyVariables = 0, chunks = 0, lostChunks = 0, freedChunks = 0;
    USize Regions() const { return regions.size(); }
    // Which heap blocks of the console were reached.
    void Coverage(int& reached, int& all, U64& bytesReached, U64& bytes)
    {
        reached = all = 0; bytesReached = bytes = 0;
        for (auto& b : image.blocks) {
            if (!b.second.used) continue;
            all++; bytes += b.second.size;
            auto p = pages.find(b.first >> 8);
            bool hit = false;
            for (U32 page = b.first >> 8; page <= (b.first + b.second.size) >> 8 && !hit; page++)
                if ((p = pages.find(page)) != pages.end()) for (int r : p->second) if (regions[r].there < b.first + b.second.size && regions[r].there + regions[r].size > b.first) { hit = true; break; }
            if (hit) { reached++; bytesReached += b.second.size; }
        }
    }

private:
    std::set<int> single;
    void AddSingle(const std::string& name) { for (size_t i = 0; i < table.types.size(); i++) if (table.types[i].name == name) single.insert(i); }
    struct Later { U32 there; const char* here; int type; std::string path, key; };
    struct Untyped { U32 there; const char* here; std::string path, key; U32 at; };
    const StateTable& table;
    const Image& image;
    std::vector<StateType> types;
    int plain[5];
    std::vector<Region> regions;
    std::unordered_map<U32, std::vector<int>> pages;         // regions by the 256 bytes that they touch
    std::set<std::pair<U32, int>> views;
    std::deque<int> queue;
    std::deque<Later> later;
    std::vector<Untyped> untyped;
    std::unordered_map<U32, const char*> pairs;
    std::unordered_set<U32> unsetBytes;     // addresses there
    bool writeUnset;
    enum { kUnsetValue = 205 };
    double apart = HUGE_VAL;            // the difference that Differ is told next, if it is one of decimals
    int trial = 0, faults = 0, matched = 0;
    U32 only = 0;

    // ---- names ----
    static std::string PathOf(const Frame* f)
    {
        std::vector<const Frame*> way;
        for (; f->up; f = f->up) way.push_back(f);
        std::string s = f->region->path;
        for (size_t i = way.size(); i--;) {
            if (way[i]->index >= 0) s += Text("[%d]", way[i]->index);
            if (way[i]->name && way[i]->name[0] != '<' && way[i]->name[0] != '(') { s += "."; s += way[i]->name; }
        }
        return s.size() > 230 ? ".." + s.substr(s.size() - 228) : s;
    }
    // The class and the member that hold a value. A vector or a nameless part belongs to the member of the class around it.
    static std::string KeyOf(const Frame* f)
    {
        std::string s;
        for (; f->up; f = f->up) {
            if (f->type && !f->type->value && f->type->name[0] != '(') return f->type->name + s;
            if (f->name && f->name[0] != '<' && f->name[0] != '(') s = "." + std::string(f->name) + s;
            else if (f->index >= 0 && s.compare(0, 2, "[]")) s = "[]" + s;
        }
        return f->region->key + s;
    }
    void Add(const std::string& key, const char* kind, const std::string& path, const std::string& there, const std::string& here, U32 at)
    {
        Difference& d = differences[{ key, kind }];
        d.most = HUGE_VAL;
        if (d.count++ < kExamples) d.examples.push_back({ path, there, here, at });
    }
    // Nobody has written here since the memory was allocated. What the console has there is left over from something else.
    bool Unset(U32 a, const void* h, USize size)
    {
        const U8* bytes = (const U8*)h;
        bool all = true;
        for (USize i = 0; i < size; i++) if (bytes[i] != kUnsetValue) all = false;
        if (writeUnset) { if (all && !trial) for (U32 i = 0; i < size; i++) unsetBytes.insert(a + i); return all; }
        if (!unsetBytes.count(a)) return false;
        if (!trial) unset++;
        return true;
    }
    bool UnsetBytes(U32 a, const char* there, const char* here, U32 count)
    {
        for (U32 i = 0; i < count; i++) {
            if (writeUnset) { if ((U8)here[i] == kUnsetValue) unsetBytes.insert(a + i); }
            else if (there[i] != here[i] && !unsetBytes.count(a + i)) return false;
        }
        if (!trial) unset++;
        return true;
    }
    template <class There, class Here> void Differ(const char* kind, const Frame* f, U32 at, There there, Here here)
    {
        if (trial) { faults++; return; }
        Difference& d = differences[{ KeyOf(f), kind }];
        if (!(apart <= d.most)) d.most = apart == apart ? apart : HUGE_VAL;
        apart = HUGE_VAL;
        if (d.count++ < kExamples) d.examples.push_back({ PathOf(f), there(), here(), at });
    }
    std::string Where(U32 a)
    {
        auto p = pages.find(a >> 8);
        if (p != pages.end()) for (int i : p->second) if (a >= regions[i].there && a < regions[i].there + std::max(1u, regions[i].size)) return Text("%08X %s+%#x", a, regions[i].path.c_str(), a - regions[i].there);
        Block b = image.BlockAt(a);
        return Text("%08X%s", a, !b.start ? "" : b.used ? " in a block that was not reached" : " in freed memory");
    }
    std::vector<int> byHere;
    std::string WhereHere(const char* h)
    {
        if (byHere.size() != regions.size()) {
            byHere.resize(regions.size());
            for (size_t i = 0; i < byHere.size(); i++) byHere[i] = i;
            std::sort(byHere.begin(), byHere.end(), [&](int a, int b) { return regions[a].here < regions[b].here; });
        }
        auto i = std::upper_bound(byHere.begin(), byHere.end(), h, [&](const char* h, int r) { return h < regions[r].here; });
        for (int k = 0; k < 40 && i != byHere.begin(); k++) {
            const Region& r = regions[*--i];
            if (h < r.here + std::max(1u, r.count * types[r.type].here)) return Text("%s+%#x", r.path.c_str(), (U32)(h - r.here));
        }
        return Text("%s+%#llx%s", InArena(h) ? "arena" : "program", (unsigned long long)(h - (InArena(h) ? gArena : sProgram)), Readable(h, 1) ? "" : " which may not be read");
    }

    // ---- objects ----
    void AddRegion(U32 there, const char* here, int type, U32 count, U32 part, const std::string& path, const std::string& key)
    {
        const StateType& t = types[type];
        U32 size = part ? part : count * t.there;
        int n = regions.size();
        regions.push_back({ there, size, here, type, count, part, path, key });
        for (U32 p = there >> 8; p <= (there + size) >> 8; p++) pages[p].push_back(n);
        queue.push_back(n);
        views.insert({ there, type });
    }
    // Whether an object of the class `outer` has one of the class `inner` at its start.
    bool Begins(int outer, int inner) const
    {
        for (const StateMember& m : types[outer].members) if (m.type && m.there == 0) {
            int t = m.type;
            while (types[t].kind == StateType::kArray) t = types[t].to;
            if (t == inner || Begins(t, inner)) return true;
        }
        return types[outer].kind == StateType::kUnion;
    }
    // The places here that fit to byte `at` of a value there. The start of an object is also the start of its first member.
    bool Places(int type, U32 at, const char* here, const char* wanted, int wantedType, bool* typed)
    {
        const StateType& t = types[type];
        if (at == 0 && here == wanted) {
            // An object of another class: its member there is not what the pointer means. A member or a base at its start may be.
            if (typed && (wantedType == type || (t.kind == StateType::kStruct && types[wantedType].kind == StateType::kStruct && !Begins(type, wantedType) && !Begins(wantedType, type)))) *typed = true;
            if (!typed || *typed) return true;
        }
        if (at == t.there && here + t.here == wanted) return true;
        if (at >= t.there) return false;
        bool good = at == 0 && here == wanted;
        if (t.kind == StateType::kArray) {
            const StateType& e = types[t.to];
            if (!e.there) return good;
            U32 i = at / e.there;
            return Places(t.to, at - i * e.there, here + i * e.here, wanted, wantedType, typed) || good;
        }
        if (t.kind == StateType::kStruct || t.kind == StateType::kUnion) {
            for (const StateMember& m : t.members)
                if (m.type && at >= m.there && at <= m.there + types[m.type].there && Places(m.type, at - m.there, here + m.here, wanted, wantedType, typed)) good = true;
            return good;
        }
        return good || (t.there == t.here && here + at == wanted);
    }
    // 1: both lead to the same place of a known object, -1: they do not, 0: nothing is known about the place there.
    int Fits(U32 a, const char* h, int type, bool* typed)
    {
        auto p = pages.find(a >> 8);
        if (p == pages.end()) return 0;
        bool known = false, good = false;
        for (size_t k = 0; k < p->second.size(); k++) {
            const Region& r = regions[p->second[k]];
            if (a < r.there || a > r.there + r.size) continue;
            U32 z = types[r.type].there, at = a - r.there, i = z ? std::min(at / z, r.count ? r.count - 1 : 0) : 0;
            if (at < r.size || !r.size) known = true;       // the end of one object is often the start of another
            if (Places(r.type, at - i * z, r.here + (USize)i * types[r.type].here, h, type, typed)) { good = true; if (!typed || *typed) return 1; }
        }
        return good ? 1 : known ? -1 : 0;
    }
    int ClassThere(U32 a, const StateType& t) const
    {
        if (t.vtableThere < 0) return 0;
        auto i = table.classThere.find(image.Word(a + t.vtableThere));
        return i == table.classThere.end() ? 0 : i->second;
    }
    int ClassHere(const char* h, const StateType& t) const
    {
        if (t.vtableHere < 0) return 0;
        auto i = table.classHere.find(*(const char* const*)(h + t.vtableHere));
        return i == table.classHere.end() ? 0 : i->second;
    }
    static bool IsText(const char* s, int& length)
    {
        int plain = 0;
        for (length = 0; length < 2000 && s[length]; length++) {
            if ((U8)s[length] < 0x20 && !strchr("\t\r\n\1\2", s[length])) return false;
            if ((U8)s[length] < 0x7F) plain++;
        }
        return length < 2000 && plain * 2 >= length;
    }

    // Two places that a pointer leads to and that are not known yet become one object.
    void Follow(U32 a, const char* h, int type, const std::string& path, const std::string& key, int limit, bool inside)
    {
        const StateType* t = &types[type];
        bool typed = false;
        int fits = Fits(a, h, type, &typed);
        if (fits && typed) return;
        if (fits < 0) { if (inside && Readable(h, 1)) Add(key, "place", path, Where(a), WhereHere(h), a); return; }
        Block b = image.BlockAt(a);
        bool start = b.start == a;
        if (!start && !inside && a >= kStaticEnd) { later.push_back({ a, h, type, path, key }); return; }
        if (!Readable(h, t->here)) {
            if (InArena(h)) { stale++; staleKeys[key + " (freed here)"]++; }     // whoever used it would have been stopped by the sanitizer
            else Add(key, "address", path, Where(a), WhereHere(h), a);
            return;
        }
        if (t->vtableThere >= 0) {
            int there = ClassThere(a, *t), here = ClassHere(h, *t);
            if (there && here && there != here) { Add(key, "class", path, types[there].name, types[here].name, a); return; }
            if (there && there == here && types[there].vtableThere == t->vtableThere && types[there].there >= t->there && Readable(h, types[there].here)) { type = there; t = &types[type]; }
        }
        if (!views.insert({ a, type }).second) return;
        U32 count = 1, z = t->there;
        USize room = RoomFrom(h);
        if (z && b.start && a - b.start <= 8 && !single.count(type)) {
            U32 rest = b.start + b.size - a;
            count = rest / z;
            if (!start) count = a - b.start == 8 && image.Word(b.start) <= count ? image.Word(b.start) : 1;      // new[] of a class with a destructor keeps the number
            // The console rounds the size of a block up. Here the size is exact, and it has to fit as well: otherwise the block has something else behind it.
            U32 mine = room / t->here;
            if (start && count > 1 && mine && limit <= 0) {
                bool fits = room % t->here == 0 && mine <= count && rest - mine * z < 32;
                if (!fits) oddBlocks[Text("%s: %u of %u bytes there, %u of %u here", key.c_str(), rest / z, z, mine, t->here)]++;
                count = fits ? mine : 1;
            }
        }
        if (limit < 0) count = 0;
        if (limit > 0) count = std::min(count, (U32)limit);
        if (!count) return;
        while (count > 1 && !Readable(h, (USize)count * t->here)) count /= 2;
        AddRegion(a, h, type, count, 0, path, key);
        // an array of variable length at the end of the class
        if (count == 1 && start && !t->members.empty()) {
            const StateMember& m = t->members.back();
            if (m.type && types[m.type].kind == StateType::kArray && types[m.type].count <= 1) {
                const StateType& e = types[types[m.type].to];
                U32 n = e.there && b.size > m.there ? (b.size - m.there) / e.there : 0;
                if (n > 1 && room > m.here && (room - m.here) / e.here >= n - 1 && Readable(h + m.here, (USize)(n - 1) * e.here))
                    AddRegion(a + m.there, h + m.here, types[m.type].to, std::min(n, (U32)((room - m.here) / e.here)), 0, path + "." + m.name, t->name + "." + m.name + "[]");
            }
        }
    }

    void Function(U32 a, const char* h, const Frame* f, U32 at)
    {
        functions++;
        auto range = table.code.equal_range(a);
        for (auto i = range.first; i != range.second; ++i) if (i->second == h) { equal++; return; }
        auto name = table.codeThere.find(a);
        auto old = pairs.insert({ a, h });
        if (range.first == range.second && old.first->second == h) { untypedOpen++; if (!trial) openKeys["function " + (name == table.codeThere.end() ? Text("%08X", a) : name->second)]++; return; }
        std::string here = "another function";
        for (auto& c : table.code) if (c.second == h) { here = table.codeThere.find(c.first)->second; break; }
        Differ("function", f, at, [&] { return std::string(name == table.codeThere.end() ? Text("%08X", a) : name->second); }, [&] { return std::string(here); });
    }

    void Pointer(U32 a, const char* h, int to, const Frame* f, U32 at, int limit = 0)
    {
        pointers++;
        if (!Image::Has(a)) {           // 0, or a number that shares the place of a pointer
            if ((U32)(AddrBits)h == a) equal++;
            else Differ(a && h ? "number" : "null", f, at, [&] { return std::string(Text("%08X", a)); }, [&] { return std::string(h ? WhereHere(h) : "0"); });
            return;
        }
        if (!h) { Differ("null", f, at, [&] { return std::string(trial ? "" : Where(a)); }, [&] { return std::string("0"); }); return; }
        if (a >= kText && a < kTextEnd) { Function(a, h, f, at); return; }
        const StateType* t = to ? &types[to] : 0;
        bool chars = t && t->kind == StateType::kChar;
        if (chars) {
            const char* s = (const char*)image.At(a);
            int n;
            if (IsText(s, n)) {
                texts++;
                std::string here = TextHere(h, n + 1);
                if (Readable(h, 1) && here == std::string(s, n)) { equal++; matched++; return; }
                if (n || Fits(a, h, 0, 0) < 0) { Differ("text", f, at, [&] { return std::string("\"" + std::string(s, n) + "\""); }, [&] { return std::string(Readable(h, 1) ? "\"" + TextHere(h, 200) + "\"" : WhereHere(h)); }); return; }
            }
        }
        bool typed = false;
        int fits = Fits(a, h, to, to ? &typed : 0);
        if (fits > 0) { equal++; matched++; if (typed || !t) return; }
        if (fits < 0) { if (trial) faults++; else if (InArena(h) && !Readable(h, 1)) { stale++; staleKeys[KeyOf(f) + " (freed here)"]++; } else Differ("place", f, at, [&] { return std::string(Where(a)); }, [&] { return std::string(WhereHere(h)); }); return; }
        if (trial) return;
        Block b = image.BlockAt(a);
        if (a >= kStaticEnd && !b.used) { stale++; staleKeys[KeyOf(f)]++; return; }         // freed, or on a stack
        if (!t || !t->there || chars) { if (!fits) untyped.push_back({ a, h, PathOf(f), KeyOf(f), at }); return; }
        std::string path = PathOf(f), key = KeyOf(f);
        Follow(a, h, to, t->kind == StateType::kStruct ? path : "*" + path, t->kind == StateType::kStruct && !t->value ? t->name : key + "[]", limit, false);
    }

    void Number(U32 a, const char* h, const StateType& t, const Frame* f)
    {
        values++;
        U64 here = 0;
        memcpy(&here, h, t.here);
        if (t.there == 8) {
            U64 there = (U64)image.Word(a) << 32 | image.Word(a + 4);
            double x, y;
            memcpy(&x, &there, 8); memcpy(&y, &here, 8);
            if (there == here) equal++;
            else if (Unset(a, h, 8)) {}
            else if (t.kind == StateType::kFloat && fabs(x - y) <= std::max(1e-3, 1e-4 * fabs(x))) close++;
            else Differ("number", f, a, [&] { return std::string(t.kind == StateType::kFloat ? Text("%.9g", x) : Text("%llX", (unsigned long long)there)); }, [&] { return std::string(t.kind == StateType::kFloat ? Text("%.9g", y) : Text("%llX", (unsigned long long)here)); });
            return;
        }
        U32 there = image.Number(a, t.there);
        if (there == (U32)here) { equal++; return; }
        if (Unset(a, h, t.here)) return;
        if (t.there == 4 && Image::Has(there)) if (const char* target = CellTarget(here)) { cells++; Pointer(there, target, 0, f, a); return; }
        float x, y;
        U32 v = here;
        memcpy(&x, &there, 4); memcpy(&y, &v, 4);
        bool real = t.kind == StateType::kFloat || (t.there == 4 && fabsf(x) > 1e-20f && fabsf(x) < 1e20f && fabsf(y) > 1e-20f && fabsf(y) < 1e20f);
        apart = t.kind == StateType::kFloat ? fabs((double)x - y) : HUGE_VAL;
        if (real && (fabsf(x - y) <= std::max(1e-3f, 1e-4f * fabsf(x)) || (x != x && y != y))) { close++; return; }
        // As far apart as this value also is in the console's program when its results are rounded up or down at random.
        if (t.kind == StateType::kFloat && fabsf(x - y) <= kSpread * image.Spread(a)) { rounded++; return; }
        Differ("number", f, a, [&] { return std::string(t.kind == StateType::kFloat ? Text("%.9g", x) : Text("%u (%#x)", there, there)); }, [&] { return std::string(t.kind == StateType::kFloat ? Text("%.9g", y) : Text("%u (%#x)", v, v)); });
    }

    void Value(U32 a, const char* h, int type, const Frame* f, int limit = 0)
    {
        const StateType& t = types[type];
        switch (t.kind) {
        case StateType::kPointer: case StateType::kCode: case StateType::kWide: if (image.Word(a) != *(const U32*)h && Unset(a, h, 8)) return; break;
        case StateType::kMember: if (*(const U32*)h && Unset(a + 4, h, 8)) return; break;
        default: break;
        }
        switch (t.kind) {
        case StateType::kNone: break;
        case StateType::kInt: case StateType::kChar: case StateType::kFloat: case StateType::kCell: Number(a, h, t, f); break;
        case StateType::kPointer: Pointer(image.Word(a), *(const char* const*)h, t.to, f, a, limit); break;
        case StateType::kCode: Pointer(image.Word(a), *(const char* const*)h, 0, f, a); break;
        case StateType::kWide: {
            U32 there = image.Word(a);
            if (*(const U32*)h == there) { values++; equal++; }
            else Pointer(there, *(const char* const*)h, 0, f, a);
            break;
        }
        case StateType::kMember: {      // there: S16 to add to the object, S16 place in the vtable or -1, function; here: function or 1 + 8 * place, to add
            U32 function = image.Word(a + 4);
            int place = (S16)image.Number(a + 2, 2);
            const char* here = *(const char* const*)h;
            if (place > 0) { pointers++; if ((AddrBits)here & 1 && (AddrBits)here / 8 + 1 == (AddrBits)place) equal++; else Differ("function", f, a, [&] { return std::string(Text("place %d of the vtable", place)); }, [&] { return std::string(Text("%#llx", (unsigned long long)here)); }); }
            else if (place == 0) { pointers++; if (!here) equal++; else Differ("null", f, a, [&] { return std::string("0"); }, [&] { return std::string(WhereHere(here)); }); }
            else Pointer(function, here, 0, f, a);
            break;
        }
        case StateType::kArray: {
            const StateType& e = types[t.to];
            if (e.there == 1 && e.members.empty() && !e.to) {
                const char* s = (const char*)image.At(a);
                values++;
                if (Same(s, h, t.count)) equal++;
                else if (strnlen(s, t.count) < t.count && *s && Same(s, h, strnlen(s, t.count) + 1)) tails++;        // the same text, other bytes behind its end
                else if (UnsetBytes(a, s, h, t.count)) {}
                else {
                    std::string x, y;
                    int n;
                    bool text = IsText(s, n) && n > 1;
                    U32 first = 0;
                    while (s[first] == h[first]) first++;
                    if (text) { x = std::string(s, strnlen(s, t.count)); y = std::string(h, strnlen(h, t.count)); }
                    else { x = Text("at %u:", first); y = x; for (U32 i = first; i < std::min(first + 12, t.count); i++) { x += Text(" %02X", (U8)s[i]); y += Text(" %02X", (U8)h[i]); } }
                    Differ("bytes", f, a, [&] { return std::string(x); }, [&] { return std::string(y); });
                }
                break;
            }
            for (U32 i = 0; i < t.count; i++) {
                Frame next = { f, 0, (int)i, 0, 0 };
                Value(a + i * e.there, h + i * e.here, t.to, &next);
            }
            break;
        }
        case StateType::kStruct: Members(a, h, t, f); break;
        case StateType::kUnion: Union(a, h, t, f); break;
        }
    }

    void Bits(U32 a, const char* h, const StateMember& m, const Frame* f)
    {
        U64 word = 0;
        memcpy(&word, h + m.here, (m.shiftHere + m.bits + 7) / 8);
        U32 mask = m.bits >= 32 ? ~0u : (1u << m.bits) - 1;
        U32 there = image.Number(a + m.there, m.wordSize) >> m.shiftThere & mask, here = (U32)(word >> m.shiftHere) & mask;
        values++;
        if (there == here) equal++;
        else if (Unset(a + m.there + m.wordSize - 1 - (m.shiftThere + m.bits - 1) / 8, h + m.here + m.shiftHere / 8, (m.shiftHere % 8 + m.bits + 7) / 8)) {}
        else Differ("number", f, a + m.there, [&] { return std::string(Text("%u", there)); }, [&] { return std::string(Text("%u", here)); });
    }

    void Members(U32 a, const char* h, const StateType& t, const Frame* f)
    {
        U32 part = only;
        only = 0;
        const Rules& rules = RulesOf(t);
        for (size_t i = 0; i < t.members.size(); i++) {
            const StateMember& m = t.members[i];
            const Rule& rule = rules[i];
            if ((part && m.there >= part) || rule.skip) continue;
            Frame owner = { f, 0, -1, &t, 0 }, next = { &owner, m.name, -1, 0, 0 };
            if (!m.type) { Bits(a, h, m, &next); continue; }
            if (rule.choice) picked = MemberInUse(t, m.name, a, 0);
            if (rule.keys && !rule.element && !trial) Align(image.Word(a + m.there), *(const char* const*)(h + m.here), types[m.type].to, rule.keys, &next);
            if (rule.opaque) { Opaque(a + m.there, h + m.here, types[m.type], &next); continue; }
            Value(a + m.there, h + m.here, m.type, &next, rule.count ? CountOf(a, t, *rule.count) : 0);
            if (rule.element) {
                if (rule.keys && !trial) Align(image.Word(a + m.there), *(const char* const*)(h + m.here), rule.element, rule.keys, &next);
                Elements(a + m.there, h + m.here, types[m.type], rule.element, &next);
            }
        }
    }
    // What the members of a key hold, as text. A member may lie behind pointers.
    std::string KeyThere(U32 a, int type, const char* names) { return Keys(names, [&](const std::vector<std::string>& way) { return Look(a, 0, type, way); }); }
    std::string KeyHere(const char* h, int type, const char* names) { return Keys(names, [&](const std::vector<std::string>& way) { return Look(0, h, type, way); }); }
    template <class F> static std::string Keys(const char* names, F look)
    {
        std::string all, one;
        std::vector<std::string> way;
        for (const char* p = names;; p++) {
            if (*p && *p != ',' && *p != '.') { one += *p; continue; }
            way.push_back(one);
            one.clear();
            if (*p == '.') continue;
            all += look(way) + " ";
            way.clear();
            if (!*p) return all;
        }
    }
    std::string Look(U32 a, const char* h, int type, const std::vector<std::string>& way)
    {
        for (const std::string& name : way) {
            const StateMember* m = 0;
            for (int base = type; !m && base; ) {           // the member may belong to a base class
                const StateType& t = types[base];
                if (const char* use = MemberInUse(t, name.c_str(), a, h)) if (&name != &way.back() && use != *(&name + 1)) return use;
                m = MemberOf(t, name);
                base = 0;
                if (!m) for (const StateMember& b : t.members) if (b.name[0] == '<') { base = b.type; if (h) h += b.here; else a += b.there; break; }
            }
            if (!m || !m->type) return "?";
            if (h) h += m->here; else a += m->there;
            type = m->type;
            if (types[type].kind == StateType::kPointer) {
                if (h) h = *(const char* const*)h; else a = image.Word(a);
                type = types[type].to;
                if (!type || (h ? !Readable(h, types[type].here) : !Image::Has(a))) return "0";
                int real = h ? ClassHere(h, types[type]) : ClassThere(a, types[type]);
                if (real) type = real;
            }
        }
        const StateType& t = types[type];
        if (t.kind == StateType::kArray) return h ? TextHere(h, t.count) : std::string((const char*)image.At(a), strnlen((const char*)image.At(a), t.count));
        U32 v = 0;
        if (h) memcpy(&v, h, std::min(t.here, 4u)); else v = image.Number(a, std::min(t.there, 4u));
        if (t.kind != StateType::kFloat) return std::to_string(v);
        float x;
        memcpy(&x, &v, 4);
        return Text("%.2f", x + 0.001f);      // 0.001: no difference between 0 and -0
    }
    void Align(U32 a, const char* h, int type, const char* names, const Frame* f)
    {
        const StateMember* next = type ? MemberOf(types[type], "next") : 0;
        if (!next) return;
        std::vector<U32> there;
        std::vector<const char*> here;
        std::vector<std::string> x, y;
        for (; Image::Has(a) && there.size() < 3000; a = image.Word(a + next->there)) { there.push_back(a); x.push_back(KeyThere(a, type, names)); }
        for (; h && Readable(h, types[type].here) && here.size() < 3000; h = *(const char* const*)(h + next->here)) { here.push_back(h); y.push_back(KeyHere(h, type, names)); }
        if (x == y) return;
        // the longest common sequence
        std::vector<std::vector<U16>> best(x.size() + 1, std::vector<U16>(y.size() + 1));
        for (size_t i = x.size(); i--;) for (size_t k = y.size(); k--;) best[i][k] = x[i] == y[k] ? best[i + 1][k + 1] + 1 : std::max(best[i + 1][k], best[i][k + 1]);
        std::string path = PathOf(f);
        for (size_t i = 0, k = 0; i < x.size() || k < y.size();) {
            if (i < x.size() && k < y.size() && x[i] == y[k] && best[i][k] == best[i + 1][k + 1] + 1) { Follow(there[i], here[k], type, path + Text("(%zu)", i), types[type].name, 1, true); i++; k++; }
            else if (k == y.size() || (i < x.size() && best[i + 1][k] >= best[i][k + 1])) { Add(types[type].name, "only there", path + Text("(%zu)", i), x[i], "-", there[i]); i++; }
            else { Add(types[type].name, "only here", path + Text("(%zu)", i), "-", y[k], 0); k++; }
        }
    }
    void Opaque(U32 a, const char* h, const StateType& t, const Frame* f)
    {
        U32 n = t.kind == StateType::kArray ? t.count : 1;
        for (U32 i = 0; i < n; i++) if (image.Word(a + 4 * i) == *(const U32*)(h + 8 * i) || !Unset(a + 4 * i, h + 8 * i, 8)) Pointer(image.Word(a + 4 * i), *(const char* const*)(h + 8 * i), 0, f, a + 4 * i);
    }

    struct Rule { bool skip, opaque; const CountRule* count; int element; const char* keys; bool choice; };
    typedef std::vector<Rule> Rules;
    std::unordered_map<const StateType*, Rules> known;
    const char* picked = 0;
    static bool Fits(const char* type, const char* member, const StateType& t, const StateMember& m) { return Like(member, m.name) && Like(type, t.name.c_str()); }
    static const StateMember* MemberOf(const StateType& t, const std::string& name)
    {
        for (const StateMember& m : t.members) if (name == m.name) return &m;
        return 0;
    }
    const Rules& RulesOf(const StateType& t)
    {
        auto i = known.find(&t);
        if (i != known.end()) return i->second;
        Rules& rules = known[&t];
        for (const StateMember& m : t.members) {
            Rule rule = {};
            for (const SkipRule& r : kSkipped) if (Fits(r.type, r.member, t, m)) rule.skip = true;
            for (const OpaqueRule& r : kOpaque) if (Fits(r.type, r.member, t, m)) rule.opaque = true;
            for (const CountRule& r : kCounts) if (Fits(r.type, r.pointer, t, m)) rule.count = &r;
            for (const ListRule& r : kLists) if (Fits(r.type, r.member, t, m)) for (size_t e = 0; e < types.size(); e++) if (types[e].name == r.element) { rule.element = e; rule.keys = r.keys; }
            for (const AlignRule& r : kAligned) if (Fits(r.type, r.head, t, m)) rule.keys = r.keys;
            for (const UnionRule& r : kUnions) if (Fits(r.type, r.member, t, m)) rule.choice = true;
            rules.push_back(rule);
        }
        return rules;
    }
    // The member of a union that the rules name for this object, there or here, or 0.
    const char* MemberInUse(const StateType& t, const char* name, U32 a, const char* h) const
    {
        for (const UnionRule& r : kUnions) {
            if (strcmp(r.member, name) || !Like(r.type, t.name.c_str())) continue;
            const StateMember* m = MemberOf(t, r.flags);
            U32 flags = 0;
            if (h) memcpy(&flags, h + m->here, types[m->type].here); else flags = image.Number(a + m->there, types[m->type].there);
            if ((flags & r.mask) == r.value) return r.use;
        }
        return 0;
    }
    // The number of elements in use, or -1 for none.
    int CountOf(U32 a, const StateType& t, const CountRule& rule)
    {
        std::string name = rule.count;
        const StateType* in = &t;
        size_t dot = name.find('.');
        if (dot != std::string::npos) {
            const StateMember* m = MemberOf(t, name.substr(0, dot));
            a = image.Word(a + m->there);
            if (!Image::Has(a)) return -1;
            in = &types[types[m->type].to];
            name = name.substr(dot + 1);
        }
        const StateMember* m = MemberOf(*in, name);
        int size = types[m->type].there;
        U32 v = image.Number(a + m->there, size);
        int count = (size == 1 ? (S8)v : size == 2 ? (S16)v : (S32)v) + rule.add;
        return count > 0 ? count : -1;
    }
    // A list, or an array of them, whose links have no type.
    void Elements(U32 a, const char* h, const StateType& t, int element, const Frame* f)
    {
        if (t.kind == StateType::kArray) {
            for (U32 i = 0; i < t.count; i++) { Frame next = { f, 0, (int)i, 0, 0 }; Elements(a + i * types[t.to].there, h + i * types[t.to].here, types[t.to], element, &next); }
            return;
        }
        for (const char* end : { "head", "tail" }) {
            const StateMember* m = MemberOf(t, end);
            Pointer(image.Word(a + m->there), *(const char* const*)(h + m->here), element, f, a + m->there);
        }
    }

    // The member of a union that is in use is the one that agrees. Pointers come first: a number that agrees by accident says nothing.
    void Union(U32 a, const char* h, const StateType& t, const Frame* f)
    {
        const StateMember* best = 0;
        int least = 0, bestMatched = -1;
        if (picked) { best = MemberOf(t, picked); picked = 0; }
        for (int pass = 0; pass < 2 && !(best && !least); pass++)
            for (const StateMember& m : t.members) {
                bool pointer = m.type && (types[m.type].kind == StateType::kPointer || types[m.type].kind == StateType::kWide || types[m.type].kind == StateType::kCode);
                if (pointer != (pass == 0)) continue;
                Frame owner = { f, 0, -1, &t, 0 }, next = { &owner, m.name, -1, 0, 0 };
                U64 keep[] = { values, equal, close, pointers, cells, texts, functions, tails, untypedOpen, rounded };
                int before = faults, was = matched;
                trial++;
                if (m.type) Value(a + m.there, h + m.here, m.type, &next); else Bits(a, h, m, &next);
                trial--;
                values = keep[0]; equal = keep[1]; close = keep[2]; pointers = keep[3]; cells = keep[4]; texts = keep[5]; functions = keep[6]; tails = keep[7]; untypedOpen = keep[8]; rounded = keep[9];
                int bad = faults - before, good = matched - was;
                faults = before; matched = was;
                if (!best || bad < least || (bad == least && good > bestMatched && pointer)) { best = &m; least = bad; bestMatched = good; }
            }
        if (!best) return;
        Frame owner = { f, 0, -1, &t, 0 }, next = { &owner, best->name, -1, 0, 0 };
        if (best->type) Value(a + best->there, h + best->here, best->type, &next); else Bits(a, h, *best, &next);
    }

    // The chunks of the disc files that both have: the converter said which bytes became which members.
    void AddChunks()
    {
        std::map<std::pair<std::string, int>, std::vector<const Converted*>> sources;
        for (const Converted& c : sConverted) sources[{ Lower(c.file.c_str()), c.type }].push_back(&c);
        std::map<std::pair<std::string, int>, std::vector<const char*>> here;
        for (DatabaseObjectEntry* e = gDatabase.objects.head; e; e = e->next)
            if (e->kind == kObjectDatabaseFile)
                for (DatabaseRecord* r = e->records.head; r; r = r->next) here[{ Lower(((DatabaseFile*)e->object)->name), r->type }].push_back(r->data);
        std::map<std::pair<std::string, int>, int> seen;
        const StateVariable* database = table.Find("gDatabase");
        if (!database) return;
        // the same members of the console's structures: DatabaseObjectEntry next, object, kind, records; DatabaseRecord next, data, type; name of a DatabaseFile
        for (U32 e = image.Word(database->there + 0x10); e; e = image.Word(e)) {
            if (image.Number(e + 8, 2) != kObjectDatabaseFile) continue;
            std::string name = Lower((const char*)image.At(image.Word(e + 4) + 0x11));
            for (U32 r = image.Word(e + 0xC); r; r = image.Word(r)) {
                std::pair<std::string, int> key(name, image.Number(r + 8, 2));
                int i = seen[key]++;
                if (key.second == kRecordName || key.second == kChunkTextures || key.second == kChunkTextures86 || key.second == kChunkSoundBank) continue;
                const std::vector<const Converted*>& s = sources[key];
                const std::vector<const char*>& h = here[key];
                if (i >= (int)h.size() || s.size() < h.size()) { lostChunks++; Add("chunk", "missing", Text("%s, chunk %#x number %d", name.c_str(), key.second, i), "loaded", "not loaded", r); continue; }
                chunks++;
                AddChunk(*s[s.size() - 1 - i], image.Word(r + 4), h[i], Text("%s:%#x#%d", name.c_str(), key.second, i));
            }
        }
    }
    void AddChunk(const Converted& c, U32 there, const char* here, const std::string& path)
    {
        const ChunkRun* first = 0;
        U32 count = 0;
        int type = 0;
        auto finish = [&] {
            if (first && !Readable(here + first->to, count * types[type].here)) freedChunks++;
            else if (first) AddRegion(there + first->from, here + first->to, type, count, first->size < types[type].there ? first->size : 0, path + Text("+%#x", first->from), types[type].name);
            first = 0;
        };
        for (const ChunkRun& r : c.runs) {
            if (!r.members) {
                if (r.size && r.count && !Readable(here + r.to, r.size * r.count)) freedChunks++;
                else if (r.size && r.count) AddRegion(there + r.from, here + r.to, plain[r.size], r.count, 0, path + Text("+%#x", r.from), Text(r.from ? "chunk %#x" : "chunk %#x+0", c.type));
                continue;
            }
            auto t = table.records.find(r.members);
            if (t == table.records.end()) { Add("chunk", "missing", path, "a structure", "no type for it", there); continue; }
            if (first && r.members == first->members && r.size == types[type].there && r.from == first->from + count * r.size && r.to == first->to + count * types[type].here) { count++; continue; }
            finish();
            first = &r; count = 1; type = t->second;
        }
        finish();
    }
};

struct Known { std::string key, kind, when, reason, line; double most = HUGE_VAL; int used = 0; };
bool ReadKnown(const char* path, std::vector<Known>& known)
{
    FILE* f = fopen(path, "r");
    if (!f) { fprintf(stderr, "The list of known differences %s cannot be read: %s.\n", path, strerror(errno)); return false; }
    char line[1000];
    int number = 0;
    while (fgets(line, sizeof line, f)) {
        number++;
        if (line[0] == '#' || line[0] == '\n') continue;
        std::vector<std::string> w;
        for (char* p = strtok(line, "\t\n"); p; p = strtok(0, "\t\n")) w.push_back(p);
        if (w.size() != 4) { fprintf(stderr, "%s: a line needs member, kind, when and reason between tabs: %s\n", path, w.empty() ? "" : w[0].c_str()); fclose(f); return false; }
        Known k = { w[0], w[1], w[2], w[3], std::to_string(number) };
        size_t at = k.kind.find('<');
        if (at != std::string::npos) { k.most = atof(k.kind.c_str() + at + 1); k.kind.resize(at); }
        known.push_back(k);
    }
    fclose(f);
    return true;
}
bool Matches(const std::string& patterns, const std::string& a, const std::string& b)
{
    size_t from = 0;
    while (from <= patterns.size()) {
        size_t to = std::min(patterns.find(',', from), patterns.size());
        std::string p = patterns.substr(from, to - from);
        if (Like(p.c_str(), a.c_str()) || Like(p.c_str(), b.c_str())) return true;
        from = to + 1;
    }
    return false;
}
}

void StateCompare__Watch() { gChunkConverted = Keep; }

int StateCompare__Run(const StateTable& table, const char* path, const char* knownPath, const char* tape, const char* moment, const char* out, const char* unset, bool write)
{
    Image image;
    std::vector<Known> known;
    if (!image.Read(path) || !ReadKnown(knownPath, known)) return -1;
    bool spread = image.ReadSpread(path);
    dl_iterate_phdr(FindProgram, 0);
    const StateVariable* runtime = table.Find("gRuntimeInfo");
    if (!runtime) { fprintf(stderr, "The table of classes has no gRuntimeInfo.\n"); return -1; }
    image.AddHeap(image.Word(runtime->there + 0xC));         // RuntimeInfo::mainHeap, virtualHeap
    image.AddHeap(image.Word(runtime->there + 0x18));
    FILE* f = fopen(out, "w");
    if (!f) { fprintf(stderr, "The report %s cannot be written: %s.\n", out, strerror(errno)); return -1; }
    Walk walk(table, image, write);
    if (!write && !walk.ReadUnset(unset)) printf("  %s is not there, so memory that nobody has written is compared as well.\n", unset);
    walk.Run();
    if (write) { fclose(f); if (!walk.WriteUnset(unset)) { fprintf(stderr, "%s cannot be written.\n", unset); return -1; } return 0; }
    fprintf(f, "# member\tkind\thow many\twhy\tan example\tthere\there\taddress there\tlargest difference of decimals\n");
    int fresh = 0;
    U32 named = 0, open = 0;
    std::string when = std::string(tape) + "/" + moment;
    std::vector<std::pair<U32, std::string>> lines;
    for (auto& d : walk.differences) {
        Known* reason = 0;
        for (Known& k : known) if (Like(k.key.c_str(), d.first.first.c_str()) && Like(k.kind.c_str(), d.first.second.c_str()) && d.second.most <= k.most && Matches(k.when, moment, when)) { reason = &k; break; }
        (reason ? named : open) += d.second.count;
        if (reason) reason->used += d.second.count;
        for (auto& e : d.second.examples)
            fprintf(f, "%s\t%s\t%u\t%s\t%s\t%s\t%s\t%08X\t%.3g\n", d.first.first.c_str(), d.first.second.c_str(), d.second.count, reason ? reason->reason.c_str() : "?", e.path.c_str(), e.there.c_str(), e.here.c_str(), e.address, d.second.most);
        if (!reason) { fresh++; auto& e = d.second.examples[0]; lines.push_back({ d.second.count, Text("  %s  %s  %u times: %.150s: there %.80s, here %.80s", d.first.first.c_str(), d.first.second.c_str(), d.second.count, e.path.c_str(), e.there.c_str(), e.here.c_str()) }); }
    }
    fprintf(f, "\n# pointers that lead to things of unknown type\n");
    for (auto& k : walk.openKeys) fprintf(f, "%s\t%d\n", k.first.c_str(), k.second);
    fprintf(f, "\n# pointers there to freed memory or a stack\n");
    for (auto& k : walk.staleKeys) fprintf(f, "%s\t%d\n", k.first.c_str(), k.second);
    fprintf(f, "\n# blocks whose number of elements is not the same\n");
    for (auto& k : walk.oddBlocks) fprintf(f, "%s\t%d\n", k.first.c_str(), k.second);
    fclose(f);
    std::sort(lines.begin(), lines.end(), [](const std::pair<U32, std::string>& a, const std::pair<U32, std::string>& b) { return a.first > b.first; });
    int reached, all;
    U64 bytesReached, bytes;
    walk.Coverage(reached, all, bytesReached, bytes);
    printf("%s: %llu numbers and %llu pointers in %zu objects; %llu equal, %llu close, %s, %u differ with a name, %u without\n", when.c_str(), walk.values, walk.pointers, walk.Regions(), walk.equal, walk.close,
        spread ? Text("%llu within the spread of rounding", (unsigned long long)walk.rounded).c_str() : "no spread of rounding for this image", named, open);
    printf("  %d chunks of the disc (%d without a partner, %d parts freed here), %llu cells, %llu texts, %llu functions; %d of %d blocks, %.1f of %.1f MB reached; %llu pointers to freed memory, %llu to things of unknown type, %llu values never set here\n",
        walk.chunks, walk.lostChunks, walk.freedChunks, walk.cells, walk.texts, walk.functions, reached, all, bytesReached / 1e6, bytes / 1e6, walk.stale, walk.untypedOpen, walk.unset);
    for (const Known& k : known) if (k.used) printf("  named\t%d\t%s\t%s\t%s\n", k.used, k.key.c_str(), k.line.c_str(), k.reason.c_str());
    if (fresh) printf("%d members differ without a name in tests/state/known_differences.txt:\n", fresh);
    for (size_t i = 0; i < lines.size() && i < 60; i++) printf("%s\n", lines[i].second.c_str());
    return fresh;
}
