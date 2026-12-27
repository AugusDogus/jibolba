#include "case.h"
#include "data/heap_blocks.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

std::map<std::string, FunctionStats> Case::sStats;
const char* Case::sRunning = "";
unsigned Case::sRunningNumber;
int Case::sSearches, Case::sFound;
bool Case::sSpoil;
bool Case::sZeros;
FunctionTest* FunctionTest::sFirst;

namespace {
constexpr double kClose = 1e-5;         // relative difference of a float that counts as the same
constexpr int kReruns = 9;

U32 Read(const U8* p, int size)
{
    U32 v = 0;
    for (int i = 0; i < size; i++) v = v << 8 | p[i];
    return v;
}
void Store(U8* p, int size, U32 v)
{
    for (int i = size - 1; i >= 0; i--, v >>= 8) p[i] = (U8)v;
}
float ToFloat(U32 bits) { float f; memcpy(&f, &bits, 4); return f; }
U32 ToBits(float f) { U32 v; memcpy(&v, &f, 4); return v; }

// The head that the heap of the port (src/data/heap_blocks.cpp) keeps in front of each block, with a state that says whether it is in use.
struct HeapHead { U32 room, before, size; U8 state, ownerAndAlign; U16 check; };
enum { kHeadFree = 0xF1, kHeadUsed = 0xA5, kHeadWaits = 0xE7 };
__attribute__((no_sanitize("address"))) HeapHead HeadOf(const void* p)
{
    HeapHead head = {};
    if (HeapBlocks::Owns(p) && ((unsigned long long)p & 15) == 0) head = ((const HeapHead*)p)[-1];
    return head;
}
bool IsFreed(const void* p) { U8 state = HeadOf(p).state; return state == kHeadFree || state == kHeadWaits; }
U32 AllocatedHere(const void* p) { HeapHead head = HeadOf(p); return head.state == kHeadUsed && head.size <= head.room ? head.size : 0; }

double NumberHere(const char* p, ValueKind kind, int size)
{
    if (kind == ValueKind::kFloat) {
        if (size == 8) { double d; memcpy(&d, p, 8); return d; }
        float f; memcpy(&f, p, 4); return f;
    }
    if (size == 1) return (U8)*p;
    if (size == 2) { U16 v; memcpy(&v, p, 2); return v; }
    U32 v; memcpy(&v, p, 4);            // of 8 bytes the low half: the console has no more
    return v;
}
double NumberThere(const U8* p, ValueKind kind, int size)
{
    if (kind == ValueKind::kFloat) {
        if (size == 8) { unsigned long long v = (unsigned long long)Read(p, 4) << 32 | Read(p + 4, 4); double d; memcpy(&d, &v, 8); return d; }
        return ToFloat(Read(p, 4));
    }
    return Read(p, size);
}
// The result of a call, as the bytes that a member of the type m would have.
void ResultBytes(const Console::CallInfo& call, const ConsoleMember& m, U8* out)
{
    if (m.kind != ValueKind::kFloat) { Store(out, m.fromSize, call.result[0]); return; }
    if (m.fromSize == 4) { Store(out, 4, ToBits((float)call.floatResult)); return; }
    unsigned long long v;
    memcpy(&v, &call.floatResult, 8);
    Store(out, 4, v >> 32);
    Store(out + 4, 4, (U32)v);
}
}

const ConsoleType* Flatten(const char* name, U32 fromSize, U32 toSize, const ConsoleMember* members)
{
    static std::vector<std::vector<ConsoleMember>*> lists;      // these tables live as long as the program
    static std::vector<std::string*> names;
    auto* list = new std::vector<ConsoleMember>;
    lists.push_back(list);
    std::vector<std::pair<U32, U32>> parts;
    for (const ConsoleMember* m = members; m->name; m++) {
        if (m->kind == ValueKind::kPart) { parts.push_back({ m->from, m->to }); continue; }
        if (m->kind != ValueKind::kObjects) { list->push_back(*m); continue; }
        const ConsoleType* type = m->target();
        for (U32 i = 0; i < m->count; i++) {
            U32 from = m->from + i * type->fromSize, to = m->to + i * type->toSize;
            parts.push_back({ from, to });
            for (auto& part : type->parts) parts.push_back({ from + part.first, to + part.second });
            for (const ConsoleMember* n = type->members; n->name; n++) {
                std::string prefix = m->name;                   // empty for a base class, or ends with [0] for an array
                if (size_t array = prefix.rfind("[0]"); array != std::string::npos && array + 3 == prefix.size()) prefix = prefix.substr(0, array) + "[" + std::to_string(i) + "]";
                names.push_back(new std::string(prefix.empty() ? n->name : prefix + "." + n->name));
                ConsoleMember copy = *n;
                copy.name = copy.kind == ValueKind::kVtable ? n->name : names.back()->c_str();
                copy.from += from;
                copy.to += to;
                list->push_back(copy);
            }
        }
    }
    // The first table of virtual functions is that of the class itself. The others belong to its further base classes; those are only right if the class
    // does not override their functions.
    for (ConsoleMember& m : *list)
        if (m.kind == ValueKind::kVtable) { names.push_back(new std::string(std::string(name) + "__vtable")); m.name = names.back()->c_str(); break; }
    int count = (int)list->size();
    list->push_back({ 0 });
    return new ConsoleType { name, fromSize, toSize, list->data(), count, parts };
}

// ---- Input ----

Case::Case(const char* test, unsigned number, bool print) : mNumber(number), mTest(test), mPrint(print)
{
    mState = 14695981039346656037ull;
    for (const char* c = test; *c; c++) mState = (mState ^ (U8)*c) * 1099511628211ull;
    mState += number * 0x9E3779B97F4A7C15ull;
    Console::ResetHeap();
}
Case::~Case()
{
    for (void* p : mRooms) if (!IsFreed(p)) MemFree(p);
}
U32 Case::Bits()
{
    unsigned long long z = mState += 0x9E3779B97F4A7C15ull;     // splitmix64
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return (U32)((z ^ (z >> 31)) >> 16);
}
float Case::Range(float low, float high)
{
    if (sZeros) {
        int k = Int(0, 11);
        float f = k < 4 ? 0.0f : mLast;
        if (k < 6 && f >= low && f <= high) return f;
    }
    if (Chance(24)) {
        float special[] = { low, high, 0.0f, 1.0f };
        float f = special[Bits() % 4];
        if (f >= low && f <= high) return f;
    }
    return mLast = low + (high - low) * (float)(Bits() >> 8) / 16777216.0f;
}
Vec3f Case::Unit()
{
    if (Chance(sZeros ? 2 : 16)) { float s = Chance(2) ? 1.0f : -1.0f; int k = Int(0, 2); return Vec3f(k == 0 ? s : 0.0f, k == 1 ? s : 0.0f, k == 2 ? s : 0.0f); }
    for (;;) {
        float x = Range(-1, 1), y = Range(-1, 1), z = Range(-1, 1), l = x * x + y * y + z * z;
        if (l > 1 || l < 0.01f) continue;
        l = 1.0f / std::sqrt(l);
        return Vec3f(x * l, y * l, z * l);
    }
}
Quat Case::Rotation()
{
    Quat q;
    if (Chance(sZeros ? 3 : 24)) { q.Set(0, 0, 0, 1); return q; }
    for (;;) {
        float x = Range(-1, 1), y = Range(-1, 1), z = Range(-1, 1), w = Range(-1, 1), l = x * x + y * y + z * z + w * w;
        if (l > 1 || l < 0.01f) continue;
        l = 1.0f / std::sqrt(l);
        q.Set(x * l, y * l, z * l, w * l);
        return q;
    }
}
Mtx33 Case::Turn()
{
    Quat q = Rotation();
    float x = q.x, y = q.y, z = q.z, w = q.w;
    Mtx33 r = {{ 1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w), 2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w),
        2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y) }};
    return r;
}
Mtx44 Case::Place(float size)
{
    Mtx33 r = Turn();
    Vec3f p = Vector(size);
    Mtx44 m;
    memset((void*)&m, 0, sizeof m);
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) m.m[i][k] = r.m[3 * i + k];
    m.m[3][0] = p.x; m.m[3][1] = p.y; m.m[3][2] = p.z; m.m[3][3] = 1;
    return m;
}

// ---- Objects ----

void* Case::Room(size_t size)
{
    void* p = MemAlloc((int)size, 32);
    if (!p) { fprintf(stderr, "%s, input %u: no memory for %zu bytes\n", mTest, mNumber, size); exit(1); }
    memset(p, 0, size);
    mRooms.push_back(p);
    return p;
}
void Case::Add(void* here, const ConsoleType* type, int count, const char* name, const ConsoleType* tail, int tailCount, bool inHeap)
{
    if (!type) { fprintf(stderr, "%s: a class has no line in tests/functions/types.txt\n", mTest); exit(1); }
    U32 size = (type->fromSize * count + (tail ? tail->fromSize * tailCount : 0) + 63) & ~31;
    if (mBlocksEnd + size > Console::kBlocksEnd) { fprintf(stderr, "%s, input %u: the objects are too large for the console's side\n", mTest, mNumber); exit(1); }
    mPlaces[(char*)here] = mBlocks.size();
    mPlacesThere[mBlocksEnd] = mBlocks.size();
    mBlocks.push_back({ (char*)here, mBlocksEnd, type, count, name, inHeap, true });
    memset(Console::Memory(mBlocksEnd), 0, size);
    if (tailCount) {
        const ConsoleMember& last = type->members[type->count - 1];         // the first element of the array, or a member of it
        char* here2 = (char*)here + last.to + last.count * last.toSize;
        U32 there = mBlocksEnd + last.from + last.count * last.fromSize;
        mPlaces[here2] = mPlacesThere[there] = mBlocks.size();
        mBlocks.push_back({ here2, there, tail, tailCount, tail->name, false, true });
    }
    mBlocksEnd += size;
}
void Case::AddGlobal(const char* symbol, void* here, const ConsoleType* type, int count, const char* name)
{
    U32 address = Console::Address(symbol);
    if (!address || !type) { fprintf(stderr, "%s: the variable %s %s\n", mTest, symbol, address ? "has a class without a line in types.txt" : "is not in symbols.txt"); exit(1); }
    mPlaces[(char*)here] = mBlocks.size();
    mPlacesThere[address] = mBlocks.size();
    mBlocks.push_back({ (char*)here, address, type, count, symbol, false, true });
}
void Case::AddSame(const char* variable, void* here, int offsetThere)
{
    U32 address = Console::Address(variable);
    if (!address) { fprintf(stderr, "%s: the variable %s is not in symbols.txt\n", mTest, variable); exit(1); }
    mFunctions[here] = Read(Console::Memory(address), 4) + offsetThere;
}
void Case::AddFunction(const char* symbol, void* here)
{
    U32 address = Console::Address(symbol);
    if (!address) { fprintf(stderr, "%s: the function %s is not in symbols.txt\n", mTest, symbol); exit(1); }
    mFunctions[here] = address;
}
char* Case::Text(const char* text, int room)
{
    char* p = New<char>(std::max(room, (int)strlen(text) + 1));
    strcpy(p, text);
    return p;
}
void Case::FillMembers(void* object, const ConsoleType* type, int count, float size, int most)
{
    for (int e = 0; e < count; e++)
        for (const ConsoleMember* m = type->members; m->name; m++)
            for (int k = 0; k < (int)m->count; k++) {
                char* p = (char*)object + e * type->toSize + m->to + k * m->toSize;
                if (m->kind == ValueKind::kFloat && m->toSize == 4) { float f = Range(-size, size); memcpy(p, &f, 4); }
                else if (m->kind == ValueKind::kInteger && m->toSize <= 4) { U32 v = Bits() % ((U32)most + 1); memcpy(p, &v, m->toSize); }
            }
}

char* Case::AnyText()
{
    static const char* const kTexts[] = { "", "a", "Tak", "tak_", "TAK", "door01", "Door01_x", "12", "-3.5 4 x", "yes" };
    return Text(kTexts[Bits() % 10], 64);
}
// Gives the pointers of a filled object something to point to. The objects of one level share one object for each class.
void Case::Grow(size_t first)
{
    size_t from = first;
    for (int level = 0; level < mLevels; level++) {
        std::map<const ConsoleType*, void*> made;
        size_t end = mBlocks.size();
        for (size_t i = from; i < end; i++) {
            const Block b = mBlocks[i];
            for (int e = 0; e < b.count; e++)
                for (const ConsoleMember* m = b.type->members; m->name; m++) {
                    if (m->kind != ValueKind::kPointer || !(m->target || m->text)) continue;
                    for (int k = 0; k < (int)m->count; k++) {
                        void* p;
                        if (m->text) p = AnyText();
                        else {
                            const ConsoleType* type = m->target();
                            if (!type) continue;
                            void*& shared = made[type];
                            if (!shared) {
                                int count = type->toSize <= 64 ? 4 : 1;
                                shared = Room(type->toSize * count);
                                Add(shared, type, count, type->name);
                                FillMembers(shared, type, count, 10, 3);
                            }
                            p = shared;
                        }
                        memcpy(b.here + e * b.type->toSize + m->to + k * m->toSize, &p, sizeof p);
                    }
                }
        }
        from = end;
    }
}

bool Case::Freed(const Block& block) const { return block.inHeap && IsFreed(block.here); }

// ---- Between the two memories ----

bool Case::ToConsole(const void* here, U32* there)
{
    *there = 0;
    if (!here) return true;
    if (auto f = mFunctions.find(here); f != mFunctions.end()) { *there = f->second; return true; }
    auto it = mPlaces.upper_bound((const char*)here);
    if (it == mPlaces.begin()) return false;
    const Block& b = mBlocks[(--it)->second];
    size_t offset = (const char*)here - b.here;
    if (offset > (size_t)b.type->toSize * b.count) return false;
    U32 element = offset / b.type->toSize, rest = offset % b.type->toSize;
    *there = b.there + element * b.type->fromSize;
    if (rest == 0) return true;
    for (auto& part : b.type->parts) if (part.second == rest) { *there += part.first; return true; }
    for (const ConsoleMember* m = b.type->members; m->name; m++)
        if (m->kind != ValueKind::kVtable && rest >= m->to && rest < m->to + m->count * m->toSize) {
            *there += m->from + (rest - m->to) / m->toSize * m->fromSize;
            return true;
        }
    return false;
}
static bool IsOfTest(U32 there) { return there >= Console::kBlocks && there < Console::kHeapEnd; }

U32 Case::PointerToConsole(const void* here, bool text, const ConsoleType* target, const char* where)
{
    U32 there;
    if (ToConsole(here, &there)) return there;
    // What a constructor has allocated here becomes an object of the test.
    if (U32 size = Console::HasLevel() ? 0 : AllocatedHere(here); size && target) {
        Add((void*)here, target, size / target->toSize, target->name);
        return mBlocks.back().there;
    }
    if (text) {
        U32& copy = mTexts[here];
        if (!copy) {
            U32 size = strlen((const char*)here) + 1;
            copy = mBlocksEnd;
            memcpy(Console::Memory(copy), here, size);
            mBlocksEnd += (size + 63) & ~31;
        }
        return copy;
    }
    if (Console::HasLevel()) return 0;                          // an object of the game, left behind by an earlier call
    fprintf(stderr, "%s, input %u: %s of %s points to something that is not an object of the test\n", mTest, mNumber, where, sRunning);
    exit(1);
}
void Case::Write(size_t index)
{
    const Block b = mBlocks[index];
    U8* there = Console::Memory(b.there);
    for (int e = 0; e < b.count; e++)
        for (const ConsoleMember* m = b.type->members; m->name; m++) {
            U8* to = there + e * b.type->fromSize + m->from;
            const char* from = b.here + e * b.type->toSize + m->to;
            if (m->kind == ValueKind::kVtable) {
                U32 address = Console::Address(m->name);        // 0 for a class that never exists by itself
                Store(to, 4, address);
                continue;
            }
            for (int k = 0; k < (int)m->count; k++, to += m->fromSize, from += m->toSize) {
                if (m->kind == ValueKind::kPointer) {
                    void* p;
                    memcpy(&p, from, sizeof p);
                    Store(to, 4, PointerToConsole(p, m->text, m->target ? m->target() : 0, m->name));
                } else if (m->fromSize == 8) {
                    unsigned long long v;
                    memcpy(&v, from, 8);
                    Store(to, 4, v >> 32);
                    Store(to + 4, 4, (U32)v);
                } else {
                    U32 v = 0;
                    if (m->toSize == 1) v = (U8)*from;
                    else if (m->toSize == 2) { U16 h; memcpy(&h, from, 2); v = h; }
                    else memcpy(&v, from, 4);
                    Store(to, m->fromSize, v);
                }
            }
        }
}
Case::Snapshot Case::Take() const
{
    Snapshot s;
    for (const Block& b : mBlocks) { const U8* p = Console::Memory(b.there); s.blocks.emplace_back(p, p + b.type->fromSize * b.count); }
    s.call = mCall;
    return s;
}
void Case::Restore(const Snapshot& s)
{
    for (size_t i = 0; i < s.blocks.size(); i++) memcpy(Console::Memory(mBlocks[i].there), s.blocks[i].data(), s.blocks[i].size());
    mCall = s.call;
}
// Changes the last bit of floats in the console's input. With a level the change is larger: the places of the level's objects themselves are only
// equal but for rounding, and what just touches one of them here need not do so on the console.
void Case::Nudge()
{
    auto nudge = [&](U32 bits) {
        float f = ToFloat(bits);
        if (Console::HasLevel() && std::isfinite(f)) return ToBits(f + ((int)(Bits() % 3) - 1) * 1e-5f * std::max(1.0f, std::fabs(f)));
        return f == 0 || !std::isfinite(f) ? bits : bits + (int)(Bits() % 3) - 1;
    };
    for (size_t i = 0; i < mBefore.blocks.size(); i++) {
        const Block& b = mBlocks[i];
        for (int e = 0; e < b.count; e++)
            for (const ConsoleMember* m = b.type->members; m->name; m++)
                if (m->kind == ValueKind::kFloat && m->fromSize == 4)
                    for (int k = 0; k < (int)m->count; k++) { U8* p = Console::Memory(b.there) + e * b.type->fromSize + m->from + 4 * k; Store(p, 4, nudge(Read(p, 4))); }
    }
    for (int i = 0; i < mCall.floatCount; i++) mCall.floats[i] = ToFloat(nudge(ToBits((float)mCall.floats[i])));
}

// ---- Calls ----

void Case::Expect(const char* what, double value, double wanted)
{
    if (sSpoil) return;
    sRunning = what;
    sRunningNumber = mNumber;
    mStats = &sStats[what];
    mStats->calls++;
    if (value == wanted) mStats->equal++;
    else if (std::fabs(value - wanted) <= kClose * std::fabs(wanted)) mStats->close++;
    else Bad("it is " + std::to_string(value) + ", not " + std::to_string(wanted));
}

void Case::Begin(const char* name)
{
    sRunning = name;
    sRunningNumber = mNumber;
    mStats = &sStats[name];
    memset(&mCall, 0, sizeof mCall);
    mCall.address = Console::Address(name);
    if (!mCall.address) { fprintf(stderr, "%s: the function %s is not in symbols.txt\n", mTest, name); exit(1); }
}
void Case::PassWord(U32 word)
{
    if (mCall.wordCount < 8) mCall.words[mCall.wordCount++] = word;
    else mCall.stack[mCall.stackCount++] = word;
}
void Case::PassFloat(double value)
{
    if (mCall.floatCount < 8) mCall.floats[mCall.floatCount++] = value;
    else mCall.stack[mCall.stackCount++] = ToBits((float)value);
}
void Case::Bad(const std::string& text)
{
    mStats->bad++;
    if (mStats->example.empty()) mStats->example = std::string(mTest) + " --input " + std::to_string(mNumber) + ": " + text;
    if (mPrint) printf("    BAD %s\n", text.c_str());
}
bool Case::RunConsole()
{
    Console::Undo();
    for (size_t i = 0; i < mBlocks.size(); i++) if (!Freed(mBlocks[i])) Write(i);      // Write may add blocks
    mBefore = Take();
    mHeapStart = Console::HeapEnd();
    if (mPrint) Print("before");
    Console::Run(mCall);
    mAfter = Take();
    mStats->calls++;
    if (!mCall.error[0]) return true;
    Bad(std::string("the console's program stopped: ") + mCall.error);
    return false;
}
void Case::Forget(size_t blocks)
{
    // Arguments by value and the result go, what the function allocated stays: it can be reached from the objects of the test.
    size_t keep = blocks;
    for (size_t i = blocks; i < mBlocks.size(); i++) {
        mPlaces.erase(mBlocks[i].here);
        mPlacesThere.erase(mBlocks[i].there);
        if (mBlocks[i].there >= Console::kHeap && mBlocks[i].there < Console::kHeapEnd) mBlocks[keep++] = mBlocks[i];
    }
    mBlocks.resize(keep);
    for (size_t i = blocks; i < keep; i++) { mPlaces[mBlocks[i].here] = i; mPlacesThere[mBlocks[i].there] = i; }
}

// Whether both pointers lead to the same thing. An object that both sides have just allocated becomes an object of the test and is compared, too.
bool Case::SamePointer(const char* here, U32 there, const ConsoleMember& m)
{
    if (!here || !there) return !here && !there;
    U32 want;
    if (ToConsole(here, &want)) return want == there;
    if (!Console::IsMemory(there)) return false;
    if (m.text) return !strcmp(here, (const char*)Console::Memory(there));
    if (!IsOfTest(there)) {                                     // a constant, a variable or, with a level, any object of the program: which one is not checked
        const ConsoleType* type = m.target ? m.target() : 0;
        if (!type || std::find(mFollowed.begin(), mFollowed.end(), type) == mFollowed.end() || mPlacesThere.count(there)) return true;
        mPlaces[here] = mPlacesThere[there] = mBlocks.size();
        mBlocks.push_back({ (char*)here, there, type, 1, type->name, false, true });
        const U8* p = Console::Memory(there);
        mAfter.blocks.emplace_back(p, p + type->fromSize);
        return true;
    }
    U32 size = Console::AllocationSize(there);
    const ConsoleType* type = m.target ? m.target() : 0;
    if (!size || !type || mPlacesThere.count(there)) return false;
    mPlaces[here] = mPlacesThere[there] = mBlocks.size();
    mBlocks.push_back({ (char*)here, there, type, (int)(size / type->fromSize), std::string("new ") + type->name, true, true });
    const U8* p = Console::Memory(there);
    mAfter.blocks.emplace_back(p, p + type->fromSize * mBlocks.back().count);
    return true;
}
void Case::Compare(int block, int element, const ConsoleMember* m, const U8* there, const char* here, std::vector<Difference>* out)
{
    if (m->kind == ValueKind::kVtable) return;
    for (int k = 0; k < (int)m->count; k++, there += m->fromSize, here += m->toSize) {
        if (m->kind == ValueKind::kPointer) {
            char* p;
            memcpy(&p, here, sizeof p);
            if (!SamePointer(p, Read(there, 4), *m)) out->push_back({ block, element, m, k, here, true });
            continue;
        }
        double a = NumberThere(there, m->kind, m->fromSize), b = NumberHere(here, m->kind, m->fromSize == 8 ? 8 : std::min(m->toSize, m->fromSize));
        if (a == b || (a != a && b != b)) continue;
        double largest = std::max(std::fabs(a), std::fabs(b)), relative = std::fabs(a - b) / largest;
        bool close = m->kind == ValueKind::kFloat && relative <= kClose;
        if (close) mStats->worst = std::max(mStats->worst, relative);
        out->push_back({ block, element, m, k, here, !close });
    }
}
std::string Case::Where(const Difference& d) const
{
    if (d.block < 0) return "the result";
    const Block& b = mBlocks[d.block];
    std::string s = b.name + " " + std::to_string(d.block);
    if (b.count > 1) s += "[" + std::to_string(d.element) + "]";
    if (*d.member->name) s += std::string(".") + d.member->name;
    if (d.k) s += " + " + std::to_string(d.k);
    return s;
}
bool Case::Spoil()
{
    for (int tries = 0; tries < 100 && !mBlocks.empty(); tries++) {
        const Block& b = mBlocks[Bits() % mBlocks.size()];
        const ConsoleMember& m = b.type->members[Bits() % b.type->count];
        if (!b.compared || Freed(b) || m.toSize > 4 || (m.kind != ValueKind::kFloat && m.kind != ValueKind::kInteger)) continue;
        char* p = b.here + Bits() % b.count * b.type->toSize + m.to + Bits() % m.count * m.toSize;
        float f;
        if (m.kind == ValueKind::kInteger) { *p ^= 1; return true; }
        memcpy(&f, p, 4);
        f += 0.001f * std::max(1.0f, std::fabs(f));
        memcpy(p, &f, 4);
        return true;
    }
    return false;               // it has nothing to change
}
void Case::Judge(const void* result, const ConsoleType* type)
{
    bool spoiled = sSpoil && Spoil();
    if (sSpoil && !spoiled) return;
    mStats->spoiled += spoiled;
    std::vector<Difference> differences;
    const Snapshot& after = mAfter;
    if (type) {
        U8 bytes[8];
        ResultBytes(after.call, type->members[0], bytes);
        Compare(-1, 0, type->members, bytes, (const char*)result, &differences);
    }
    for (size_t i = 0; i < mBlocks.size(); i++) {               // Compare may add blocks
        if (!mBlocks[i].compared) continue;
        const ConsoleType* t = mBlocks[i].type;
        bool freed = Freed(mBlocks[i]), freedThere = mBlocks[i].inHeap && Console::IsFree(mBlocks[i].there);
        if (freed != freedThere) { Bad(mBlocks[i].name + " " + std::to_string(i) + (freed ? " was freed here, but not on the console" : " was not freed here, but on the console")); return; }
        if (freed) { mBlocks[i].compared = false; continue; }
        const std::vector<U8> there = after.blocks[i];
        for (int e = 0; e < mBlocks[i].count; e++)
            for (const ConsoleMember* m = t->members; m->name; m++)
                Compare(i, e, m, &there[e * t->fromSize + m->from], mBlocks[i].here + e * t->toSize + m->to, &differences);
    }
    if (mPrint) Print("after");
    if (differences.empty()) { mStats->equal++; return; }
    if (std::none_of(differences.begin(), differences.end(), [](const Difference& d) { return d.wrong; })) { mStats->close++; return; }

    std::vector<Snapshot> runs = { mAfter };
    U32 heapBefore = Console::HeapEnd(), heapEnd = heapBefore;
    for (int i = 0; i < kReruns; i++) {
        Console::Undo();
        Console::SetHeapEnd(mHeapStart);
        Restore(mBefore);
        static const Console::Rounding kRoundings[kReruns] = { Console::kUnfused, Console::kUpward, Console::kDownward, Console::kTowardZero,
            Console::kUnfused, Console::kUnfused, Console::kUpward, Console::kDownward, Console::kNearest };
        if (i >= 4) Nudge();
        mCall.rounding = kRoundings[i];
        Console::Run(mCall);
        if (!mCall.error[0]) runs.push_back(Take());
        heapEnd = std::max(heapEnd, Console::HeapEnd());
    }
    Console::SetHeapEnd(heapEnd);
    for (const Difference& d : differences) {
        if (!d.wrong) continue;
        const ConsoleMember& m = *d.member;
        double low = INFINITY, high = -INFINITY, first = 0, here = 0;
        bool good = false, notNumber = false;
        std::string values;
        if (m.kind != ValueKind::kPointer) here = NumberHere(d.here, m.kind, m.fromSize == 8 ? 8 : std::min(m.toSize, m.fromSize));
        for (const Snapshot& s : runs) {
            U8 bytes[8];
            const U8* p = bytes;
            if (d.block < 0) ResultBytes(s.call, m, bytes);
            else p = &s.blocks[d.block][d.element * mBlocks[d.block].type->fromSize + m.from + d.k * m.fromSize];
            if (m.kind == ValueKind::kPointer) {
                char* pointer;
                memcpy(&pointer, d.here, sizeof pointer);
                U32 want;
                if (ToConsole(pointer, &want) && want == Read(p, 4)) good = true;
                if (&s == &runs[0]) first = Read(p, 4);
                continue;
            }
            double v = NumberThere(p, m.kind, m.fromSize);
            if (&s == &runs[0]) first = v;
            if (v != v) notNumber = true;
            else { low = std::min(low, v); high = std::max(high, v); }
            if (v == here) good = true;
        }
        if (m.kind == ValueKind::kFloat) {
            double slack = 2 * (high - low) + kClose * std::max(std::fabs(low), std::fabs(high));
            if (here != here ? notNumber : here >= low - slack && here <= high + slack) good = true;
        }
        if (good) continue;
        char text[256];
        std::string where = Where(d);
        if (m.kind == ValueKind::kPointer) snprintf(text, sizeof text, "%s points to something else (%#llx here, %#x on the console)", where.c_str(), *(const unsigned long long*)d.here, (U32)first);
        else snprintf(text, sizeof text, m.kind == ValueKind::kFloat ? "%s is %.9g, on the console %.9g (%.9g to %.9g with other rounding)" : "%s is %.0f, on the console %.0f (%.0f to %.0f with other rounding)",
            where.c_str(), here, first, low, high);
        Bad(text);
        return;
    }
    mStats->rounding++;
}

void Case::Print(const char* title)
{
    printf("%s, input %u, %s, %s\n", mTest, mNumber, sRunning, title);
    if (!strcmp(title, "before")) {
        for (int i = 0; i < mCall.wordCount; i++) printf("    r%d %#x\n", 3 + i, mCall.words[i]);
        for (int i = 0; i < mCall.floatCount; i++) printf("    f%d %.9g\n", 1 + i, mCall.floats[i]);
    } else printf("    result on the console %#x or %.9g\n", mAfter.call.result[0], mAfter.call.floatResult);
    for (size_t i = 0; i < mBlocks.size(); i++) {
        const Block& b = mBlocks[i];
        if (Freed(b)) { printf("    %s %zu: freed\n", b.name.c_str(), i); continue; }
        for (int e = 0; e < b.count && e < 16; e++) {
            printf("    %s %zu[%d] at %#x:", b.name.c_str(), i, e, b.there);
            for (const ConsoleMember* m = b.type->members; m->name; m++)
                for (int k = 0; k < (int)m->count && k < 16 && m->kind != ValueKind::kVtable; k++) {
                    const U8* there = Console::Memory(b.there) + e * b.type->fromSize + m->from + k * m->fromSize;
                    const char* here = b.here + e * b.type->toSize + m->to + k * m->toSize;
                    if (k == 0) printf(" %s", m->name);
                    if (m->kind == ValueKind::kPointer) { printf(" %#x", Read(there, 4)); continue; }
                    double x = NumberThere(there, m->kind, m->fromSize), y = NumberHere(here, m->kind, m->fromSize == 8 ? 8 : std::min(m->toSize, m->fromSize));
                    printf(" %.9g", y);
                    if (x != y) printf(" (console %.9g)", x);
                }
            printf("\n");
        }
    }
}
