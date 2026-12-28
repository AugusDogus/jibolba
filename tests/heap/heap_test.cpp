// The game's heap, its stacks and the table of script cells without the game: heap_test [SEED]. Exit code 0: all good.
#include "game/functions.h"
#include "data/cell.h"
#include "data/heap.h"
#include "data/heap_blocks.h"
#include "sdk/os_context.h"
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#if defined(__unix__) || defined(__APPLE__)
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#define CAN_FORK 1
#endif

namespace {
int gBad;
#define EXPECT(c) do { if (!(c)) { printf("BAD  line %d: %s\n", __LINE__, #c); gBad++; } } while (0)

U32 gSeed = 1;
U32 Next(U32 limit) { gSeed = gSeed * 1103515245u + 12345u; return (gSeed >> 8) % limit; }

// Random calls against a list of what every block has to hold.
void Random()
{
    struct Block { U8* p; U32 size; U8 value; };
    std::vector<Block> blocks;
    U32 before = HeapBlocks::Extent();
    for (int i = 0; i < 200000; i++) {
        U32 kind = Next(100), size = Next(20) == 0 ? Next(300000) : Next(400);
        if (blocks.size() > 3000 && kind < 50) kind = 90;
        if (kind < 50 || blocks.empty()) {
            U32 align = Next(4) ? 8 : 16u << Next(6);
            U8* p = (U8*)MemAlloc(size, align);
            if ((unsigned long long)p % align) { EXPECT(!"alignment"); return; }
            for (U32 k = 0; k < size; k++) if (p[k]) { EXPECT(!"new memory is 0"); return; }
            blocks.push_back({ p, size, (U8)(i | 1) });
            memset(p, i | 1, size);
        } else {
            Block& b = blocks[Next(blocks.size())];
            for (U32 k = 0; k < b.size; k++) if (b.p[k] != b.value) { EXPECT(!"a block keeps its contents"); return; }
            if (kind < 60) {
                U32 kept = size < b.size ? size : b.size;
                U8* p = (U8*)MemResize((char*)b.p, size);
                for (U32 k = 0; k < size; k++) if (p[k] != (k < kept ? b.value : 0) && k < kept) { EXPECT(!"resizing keeps the contents"); return; }
                b.p = p;
                b.size = size;
                memset(p, b.value, size);
            } else {
                EXPECT(MemFree(b.p) == 1);
                b = blocks.back();
                blocks.pop_back();
            }
        }
        if (i % 1000 == 0) Heap__Check();
    }
    for (Block& b : blocks) MemFree(b.p);
    Heap__Check();
    EXPECT(HeapBlocks::Extent() == before);
}

void Joins()
{
    // Freed neighbours become one block again, and shrinking gives the rest back.
#if !__has_feature(address_sanitizer)       // there each block has a guard behind it
    char* a = (char*)MemAlloc(1000, 8); char* b = (char*)MemAlloc(1000, 8); char* c = (char*)MemAlloc(1000, 8); char* end = (char*)MemAlloc(16, 8);
    EXPECT(!Heap__IsFreed(a) && !Heap__IsFreed(a + 16) && !Heap__IsFreed(0) && !Heap__IsFreed(&a));
    MemFree(a); MemFree(c); MemFree(b);
    EXPECT(Heap__IsFreed(a) && Heap__IsFreed(b) && Heap__IsFreed(c) && !Heap__IsFreed(end) && !Heap__IsFreed(b + 16));
    char* other = (char*)MemAlloc(1000, 8);
    EXPECT(other != a && other != b && other != c);         // freed memory waits
    MemFree(other);
    HeapBlocks::FreeWaiting();
    EXPECT(MemAlloc(3000, 8) == a);
    MemFree(a);
    HeapBlocks::FreeWaiting();
    a = (char*)MemAlloc(3000, 8);
    EXPECT(MemResize(a, 100) == a);
    char* rest = (char*)MemAlloc(3008 - 112 - 16, 8);        // all of it: 3000 and 100 are rounded up to 16, and each block has a head of 16
    EXPECT(rest == a + 112 + 16);
    char* moved = MemResize(a, 200);
    EXPECT(moved != a);
    MemFree(moved); MemFree(rest); MemFree(end);
#endif
    char* p = (char*)MemAlloc(100, 8);
    EXPECT(MemResize(p, 50) == p);
    EXPECT(HeapBlocks::Top() > p - gArena && HeapBlocks::Top() < kArenaSize / 4);
    MemFree(p);
    static int notFromHeap;
    EXPECT(MemFree(0) == 0 && MemFree(&notFromHeap) == 0);
    Heap__SetNextAlign(256);
    p = (char*)Heap_New(10);
    EXPECT((unsigned long long)p % 256 == 0);
    Heap_Delete(p);
}

void Counts()
{
    U32 live = HeapBlocks::gUse[HeapBlocks::kMain].live;
    HeapBlocks::ResetMost(HeapBlocks::kMain);
    void* p = MemAlloc(5000, 8);
    void* q = MemAlloc(70, 8);
    MemFree(p);
    EXPECT(HeapBlocks::gUse[HeapBlocks::kMain].live == live + 70);
    EXPECT(HeapBlocks::gUse[HeapBlocks::kMain].most == live + 5070);
    MemFree(q);
    EXPECT(gLiveBytes == (S32)live);
}

__attribute__((noinline)) void Dig(int depth) { volatile char room[1024]; room[0] = room[1023] = 1; if (depth) Dig(depth - 1); room[1] = 2; }

const char kStatic[] = "a constant";
void Cells()
{
    // On a stack in the arena: objects there are ordinary cells, only constants, statics and functions get numbers.
    int local;
    U32 cell = ScriptCell__From(&local);
    EXPECT(cell >= kCellHeap && cell < kCellHeap + kArenaSize && ScriptCell__Pointer(cell) == &local);
    int count = gOutsideCount;
    cell = ScriptCell__From(kStatic);
    EXPECT(cell >= kCellOutside && ScriptCell__Pointer(cell) == kStatic && gOutsideCount == count + 1);
    EXPECT(ScriptCell__From(kStatic) == cell && gOutsideCount == count + 1);
    cell = ScriptCell__From((const void*)&Cells);
    EXPECT(ScriptCell__Pointer(cell) == (void*)&Cells);
    EXPECT(ScriptCell__Pointer(ScriptCell__From((const void*)&printf)) == (void*)&printf);
    EXPECT(ScriptCell__From(0) == 0 && ScriptCell__Pointer(0) == 0);
    EXPECT(ScriptCell__From((void*)-1) == 0xFFFFFFFF && ScriptCell__Pointer(0xFFFFFFFF) == (void*)-1);
    EXPECT(ScriptCell__From((void*)12345) == 12345);
    char* stack = GameStack__Take(kGameStackSize, "a test");
    EXPECT(GameStack__MostUsed(stack) == 0);
    stack[kGameStackSize - 100] = 1;
    EXPECT(GameStack__MostUsed(stack) >= 100 && GameStack__MostUsed(stack) < 200);
    GameStack__Check(stack);
    GameStack__Release(stack);
    Dig(20);
}

#ifdef CAN_FORK
// Runs something that has to stop the program with a message.
void Stops(const char* what, const char* message, void (*f)())
{
    int ends[2];
    fflush(stdout);
    if (pipe(ends)) { EXPECT(!"pipe"); return; }
    pid_t child = fork();
    if (!child) {
        rlimit none = { 0, 0 };
        setrlimit(RLIMIT_CORE, &none);
        dup2(ends[1], 2);
        f();
        _exit(0);
    }
    close(ends[1]);
    std::string text;
    char part[4096];
    for (ssize_t n; (n = read(ends[0], part, sizeof part)) > 0;) text.append(part, n);
    close(ends[0]);
    int status = 0;
    waitpid(child, &status, 0);
    bool stopped = !(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    if (!stopped || text.find(message) == std::string::npos) { printf("BAD  %s: stopped %d, message: %.300s\n", what, stopped, text.c_str()); gBad++; }
}
#endif
__attribute__((no_sanitize("address"), noinline)) void Poke(char* p, int n) { for (int i = 0; i < n; i++) ((volatile char*)p)[i] = 0x77; }

void Faults()
{
#ifdef CAN_FORK
    Stops("freed twice", "was freed before", [] { void* p = MemAlloc(40, 8); MemFree(p); MemFree(p); });
    Stops("freed in the middle", "heap", [] { char* p = (char*)MemAlloc(400, 8); MemFree(p + 24); });
    Stops("written behind the end", "Most likely somebody wrote behind the block", [] { char* p = (char*)MemAlloc(4096, 8); Poke(p, 4096 + 64); MemFree(p); });
    Stops("written behind the end, found by the check", "is damaged", [] { char* p = (char*)MemAlloc(4096, 8); Poke(p, 4096 + 64); Heap__Check(); });
    Stops("a size that is damaged", "has no room", [] { MemAlloc(-5, 8); });
    Stops("a stack that is too small", "The stack of a small thing is too small", [] { char* s = GameStack__Take(4096, "a small thing"); Poke(s, 8); GameStack__Check(s); });
    Stops("memory of the host in a cell", "cannot become a script cell", [] { ScriptCell__From(malloc(1000)); });
    Stops("a cell without an address", "stands for no address", [] { ScriptCell__Pointer(kCellOutside + 0xFFFFF); });
#endif
}

[[noreturn]] void All(void*)
{
    Joins();
    Counts();
    Random();
    Cells();
    Faults();
    Heap__Check();
    Heap__Report();
    if (gBad) printf("%d faults\n", gBad);
    else printf("heap, stacks and cells: good\n");
    fflush(stdout);
    _Exit(gBad ? 1 : 0);
}
}

int main(int argc, char** argv)
{
    if (argc > 1) gSeed = strtoul(argv[1], 0, 0);
    StackContext__Switch(StackContext__OfHost(), StackContext__Create(All, 0, "the test"));
}
