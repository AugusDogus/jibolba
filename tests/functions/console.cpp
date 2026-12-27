#include "console.h"
#include "interpreter/dol.h"
#include "interpreter/ppc.h"
#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace {
std::unique_ptr<GuestMem> sMemory;
std::unique_ptr<Cpu> sCpu;
std::unordered_map<std::string, u32> sAddresses;
std::map<u32, std::string> sNames;
u32 sHeapEnd = Console::kHeap;
std::unordered_map<u32, u32> sAllocations;          // address, size
std::unordered_set<u32> sFreed;
constexpr u32 kSmallData = 0x8040CCE0;              // r2 and r13
constexpr u32 kStack = 0x7FFFFF00;
constexpr u32 kReturn = 0x80000004;                 // the address a called function returns to
constexpr u64 kMostSteps = 30000000;

struct Change { u32 address; u8 before[4]; int size; };
std::vector<Change> sChanges;
bool sHasLevel;

u32 Allocate(u32 size, u32 align)
{
    if (align < 32) align = 32;
    u32 at = (sHeapEnd + align - 1) & ~(align - 1);
    if (size > Console::kHeapEnd - at) return 0;
    sHeapEnd = at + size + 32;
    sMemory->zero(at, size);
    sAllocations[at] = size;
    return at;
}

void Hook(const char* name, HleFn fn)
{
    u32 address = Console::Address(name);
    if (!address) throw Halt(std::string("symbols.txt has no ") + name);
    sCpu->set_hle(address, std::move(fn));
}

u32 Resize(u32 from, u32 size, u32 align)
{
    sFreed.insert(from);
    u32 to = Allocate(size, align), old = Console::AllocationSize(from);
    if (to && old) memcpy(sMemory->host(to), sMemory->host(from), old < size ? old : size);
    return to;
}

// Runs like Cpu::run, but every multiplication with an addition rounds twice.
bool RunUnfused(Cpu& c, u64 end)
{
    while (c.pc != kReturn && c.steps < end) {
        u32 i = sMemory->rd32(c.pc), op = i >> 26, kind = i >> 1 & 31;
        if ((op != 59 && op != 63) || kind < 28 || (i & 1)) { c.run(c.steps + 1, kReturn); continue; }
        double product = c.f[i >> 16 & 31] * c.f[i >> 6 & 31], b = c.f[i >> 11 & 31];
        if (op == 59) product = (float)product;
        double r = kind & 1 ? product + b : product - b;        // fmadd 29, fmsub 28, fnmadd 31, fnmsub 30
        if (kind >= 30) r = -r;
        if (op == 59) r = (float)r;
        c.f[i >> 21 & 31] = r;
        if (op == 59) c.f1[i >> 21 & 31] = r;
        c.steps++;
        c.pc += 4;
    }
    return c.pc == kReturn;
}

// The heap of the console is replaced by one that never uses memory twice, and messages are dropped.
void InstallHooks()
{
    Hook("MemAlloc", [](Cpu& c) { return HleRet{true, Allocate(c.r[3], c.r[4])}; });
    Hook("Heap_New", [](Cpu& c) { return HleRet{true, Allocate(c.r[3], 32)}; });
    Hook("Heap_NewArray", [](Cpu& c) { return HleRet{true, Allocate(c.r[3], 32)}; });
    Hook("MemFree", [](Cpu& c) { sFreed.insert(c.r[3]); return HleRet{true, 1}; });
    Hook("Heap_Delete", [](Cpu& c) { sFreed.insert(c.r[3]); return HleRet{false, 0}; });
    Hook("Heap_DeleteArray", [](Cpu& c) { sFreed.insert(c.r[3]); return HleRet{false, 0}; });
    Hook("MemResize", [](Cpu& c) { return HleRet{true, Resize(c.r[3], c.r[4], 32)}; });
    Hook("MemResizeAligned", [](Cpu& c) { return HleRet{true, Resize(c.r[3], c.r[4], c.r[5])}; });
    Hook("OSReport", [](Cpu&) { return HleRet{false, 0}; });
    Hook("DebugPrintf", [](Cpu&) { return HleRet{false, 0}; });
    for (const char* name : {"DCInvalidateRange", "DCFlushRange", "DCStoreRange", "DCFlushRangeNoSync", "DCStoreRangeNoSync"}) Hook(name, [](Cpu&) { return HleRet{false, 0}; });
    for (const char* name : {"abort", "OSPanic"}) Hook(name, [name](Cpu&) -> HleRet { throw Halt(std::string("the program called ") + name); });
}
}

unsigned Console::Address(const char* name) { auto it = sAddresses.find(name); return it == sAddresses.end() ? 0 : it->second; }
const char* Console::NameAt(unsigned address) { auto it = sNames.find(address); return it == sNames.end() ? nullptr : it->second.c_str(); }
unsigned char* Console::Memory(unsigned address) { return sMemory->host(address); }
bool Console::IsMemory(unsigned address) { return address - GuestMem::kBase < GuestMem::kSpan; }
unsigned Console::AllocationSize(unsigned address) { auto it = sAllocations.find(address); return it == sAllocations.end() ? 0 : it->second; }
void Console::ResetHeap() { sHeapEnd = kHeap; sAllocations.clear(); sFreed.clear(); }
bool Console::IsFree(unsigned address) { return sFreed.count(address); }
unsigned Console::HeapEnd() { return sHeapEnd; }
void Console::SetHeapEnd(unsigned end) { sHeapEnd = end; }

bool Console::HasLevel() { return sHasLevel; }
void Console::Undo()
{
    for (size_t i = sChanges.size(); i-- > 0;) memcpy(sMemory->host(sChanges[i].address), sChanges[i].before, sChanges[i].size);
    sChanges.clear();
}
bool Console::LoadMemory(const char* image)
{
    FILE* f = fopen(image, "rb");
    size_t size = f ? fread(sMemory->host(GuestMem::kBase), 1, GuestMem::kSpan, f) : 0;
    if (f) fclose(f);
    if (size != GuestMem::kSpan) { fprintf(stderr, "%s is no memory image of the reference: it should have %u bytes.\n", image, GuestMem::kSpan); return false; }
    sMemory->write_hook = [](u32 address, int size, u32) {
        address = GuestMem::canon(address);
        if (!address || address - kBlocks < 0x80000000u - kBlocks) return;
        for (int at = 0; at < size; at += 4) {
            Change c = { address + at, {}, size - at < 4 ? size - at : 4 };
            memcpy(c.before, sMemory->host(c.address), c.size);
            sChanges.push_back(c);
        }
    };
    return sHasLevel = true;
}

void Console::Run(CallInfo& call)
{
    static const int kModes[] = { FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO, FE_TONEAREST };
    Cpu& c = *sCpu;
    c.r[2] = c.r[13] = kSmallData;
    c.r[1] = kStack - 0x100;
    for (int i = 0; i < call.wordCount; i++) c.r[3 + i] = call.words[i];
    for (int i = 0; i < call.stackCount; i++) sMemory->wr32(c.r[1] + 8 + 4 * i, call.stack[i]);
    for (int i = 0; i < call.floatCount; i++) c.f[1 + i] = call.floats[i];
    c.lr = kReturn;
    c.pc = call.address;
    call.error[0] = 0;
    fesetround(kModes[call.rounding]);
    try {
        u64 end = c.steps + kMostSteps;
        if (!(call.rounding == kUnfused ? RunUnfused(c, end) : c.run(end, kReturn))) snprintf(call.error, sizeof call.error, "no return within %llu instructions, at %08X", (unsigned long long)kMostSteps, c.pc);
    } catch (const std::exception& e) {
        snprintf(call.error, sizeof call.error, "%s, at %08X", e.what(), c.pc);
    }
    fesetround(FE_TONEAREST);
    call.result[0] = c.r[3];
    call.result[1] = c.r[4];
    call.floatResult = c.f[1];
}

bool Console::Open(const char* dol, const char* symbols)
{
    FILE* f = fopen(symbols, "r");
    if (!f) { fprintf(stderr, "The names of the console's functions are missing: %s cannot be read. It is config/G2FE78/symbols.txt.\n", symbols); return false; }
    char line[1024], name[512];
    unsigned address;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "%511s = %*[^:]:0x%x;", name, &address) == 2) { sAddresses[name] = address; sNames.emplace(address, name); }
    fclose(f);
    try {
        sMemory = std::make_unique<GuestMem>();
        sCpu = std::make_unique<Cpu>(*sMemory);
        Dol program;
        program.load(dol, *sMemory);
        sCpu->record_calls = false;
        InstallHooks();
    } catch (const std::exception& e) {
        fprintf(stderr, "The console's program cannot be used: %s (%s). It is build/G2FE78/main.dol, which configure.py and ninja make.\n", e.what(), dol);
        return false;
    }
    CallInfo start = {};
    start.address = Address("__do_global_ctors");
    Run(start);
    if (start.error[0]) { fprintf(stderr, "The console's global constructors failed: %s\n", start.error); return false; }
    return true;
}
