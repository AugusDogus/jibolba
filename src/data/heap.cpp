// The game's heaps on the PC: MemAlloc and its relatives, and the operators new and delete of the game's units (port/game_new.h). All memory comes
// from one block (port/arena.h), so that a script cell can name any place in it. The two heaps of the console are only names here.
#include "game/functions.h"
#include "game/heap.h"
#include "port/arena.h"
#if __has_feature(address_sanitizer)
#include <sanitizer/asan_interface.h>
enum { kRedZone = 32, kReuseFrom = kArenaSize / 4 * 3 };     // freed memory stays poisoned as long as there is new one: a late access is reported
#else
#define ASAN_POISON_MEMORY_REGION(p, n)
#define ASAN_UNPOISON_MEMORY_REGION(p, n)
enum { kRedZone = 0, kReuseFrom = 0 };
#endif

extern MemHeap* gCurMemPool;
extern MemHeap* gFreeMemPools;
extern MemHeap* gMemPoolList;

char gArena[kArenaSize] __attribute__((aligned(0x1000)));

namespace {
// In front of each allocation.
struct Head {
    U32 room;                       // bytes from the payload to the end of the block
    U32 size;                       // bytes that were asked for
    U32 align;
    U32 magic;
};
enum { kUsed = 0x4D454D55, kFree = 0x4D454D46, kUnit = 16, kBins = 4096 };
struct FreeBlock { FreeBlock* next; };

U32 gUsed = 64;                     // offset 0 is never given out
}
S32 gLiveBytes;
int gHeapFill = -1;                  // for the tests: the value of new memory
namespace {
FreeBlock* gBins[kBins + 1];        // blocks with room for i units; the last one takes all larger ones

Head* HeadOf(void* p) { return (Head*)p - 1; }
bool Owns(const void* p) { return p > (void*)gArena && p < (void*)(gArena + kArenaSize); }

void* Allocate(U32 size, U32 align)
{
    if (align < kUnit) align = kUnit;
    U32 room = (size + kUnit - 1) & ~(kUnit - 1);
    if (room == 0) room = kUnit;
    char* p = 0;
    if (gUsed >= kReuseFrom) {
        U32 bin = room / kUnit < kBins ? room / kUnit : kBins;
        for (FreeBlock** at = &gBins[bin]; *at; at = &(*at)->next) {
            ASAN_UNPOISON_MEMORY_REGION(*at, sizeof(FreeBlock));
            if (HeadOf(*at)->room < room || ((unsigned long long)*at & (align - 1))) continue;
            p = (char*)*at;
            *at = (*at)->next;
            break;
        }
    }
    if (!p) {
        U32 at = (gUsed + sizeof(Head) + kRedZone + align - 1) & ~(align - 1);
        if (at + room + kRedZone > kArenaSize) return 0;
        gUsed = at + room + kRedZone;
        p = gArena + at;
        HeadOf(p)->room = room;
        ASAN_POISON_MEMORY_REGION(p, room + kRedZone);
    }
    Head* head = HeadOf(p);
    head->size = size;
    head->align = align;
    head->magic = kUsed;
    ASAN_UNPOISON_MEMORY_REGION(p, size);
    gLiveBytes += size;
    if (gHeapFill >= 0) memset(p, gHeapFill, size);
    return p;
}
}

extern "C" {
MemHeap* MemPool__Create(unsigned, unsigned size, unsigned flags, const char* name, int, int, const void*)
{
    MemHeap* heap = gFreeMemPools;
    gFreeMemPools = heap->next;
    heap->next = gMemPoolList;
    gMemPoolList = heap;
    heap->size = size;
    heap->flags = flags;
    heap->name = name;
    return heap;
}
MemHeap* MemPool__SetCurrent(MemHeap* heap)
{
    MemHeap* previous = gCurMemPool;
    gCurMemPool = heap;
    return previous;
}
void* MemAlloc(int size, int align) { return Allocate(size, align); }
int MemFree(void* memory)
{
    if (!Owns(memory)) return 0;
    Head* head = HeadOf(memory);
    if (head->magic != kUsed) __builtin_trap();
    head->magic = kFree;
    gLiveBytes -= head->size;
    {
        U32 units = head->room / kUnit;
        FreeBlock** bin = &gBins[units < kBins ? units : kBins];
        ASAN_UNPOISON_MEMORY_REGION(memory, sizeof(FreeBlock));
        ((FreeBlock*)memory)->next = *bin;
        *bin = (FreeBlock*)memory;
    }
    ASAN_POISON_MEMORY_REGION(memory, head->room);
    return 1;
}
char* MemResizeAligned(char* memory, int newSize, unsigned align)
{
    Head* head = HeadOf(memory);
    if ((U32)newSize <= head->room && ((unsigned long long)memory & (align - 1)) == 0) {
        ASAN_POISON_MEMORY_REGION(memory, head->room);
        ASAN_UNPOISON_MEMORY_REGION(memory, newSize);
        gLiveBytes += newSize - head->size;
        head->size = newSize;
        return memory;
    }
    char* moved = (char*)Allocate(newSize, align);
    if (moved) memcpy(moved, memory, head->size < (U32)newSize ? head->size : newSize);
    MemFree(memory);
    return moved;
}
char* MemResize(char* memory, int newSize) { return MemResizeAligned(memory, newSize, HeadOf(memory)->align); }

static unsigned gNewAlign = 8;
void Heap__SetNextAlign(unsigned align)
{
    if (align > 8) gNewAlign = align;
}
void* Heap_New(unsigned size)
{
    unsigned align = gNewAlign;
    gNewAlign = 8;
    return Allocate(size, align);
}
void* Heap_NewArray(unsigned size) { return Heap_New(size); }
// Memory that is not from a heap is ignored, also 0.
void Heap_Delete(void* memory) { MemFree(memory); }
void Heap_DeleteArray(void* memory) { MemFree(memory); }

int MemHeap__GetFreeBytes(MemHeap*) { return kArenaSize - gUsed; }
int MemHeap__GetLowWaterMark(MemHeap*, S32* leastFree, S32* mostUsed)
{
    if (leastFree) *leastFree = kArenaSize - gUsed;
    if (mostUsed) *mostUsed = gUsed;
    return 1;
}
}

// What the settings of the heaps and the debug displays ask for.
extern "C" {
MemBlock* MemHeap__FindFirstFit(MemHeap*, int, unsigned) { return 0; }
MemBlock* MemHeap__FindBestFit(MemHeap*, int, unsigned) { return 0; }
MemBlock* MemHeap__FindLastFit(MemHeap*, int, unsigned) { return 0; }
MemBlock* MemHeap__FindFirstFitAlt(MemHeap*, int, unsigned) { return 0; }
MemBlock* MemHeap__FindLastFitAlt(MemHeap*, int, unsigned) { return 0; }
MemBlock* MemHeap__TakeFromBack(MemHeap*, MemBlock*, int, unsigned) { return 0; }
MemBlock* MemHeap__TakeFromFront(MemHeap*, MemBlock*, int, unsigned) { return 0; }
unsigned MemBlock__GetAlignment(const MemBlock*) { return 8; }
int MemBlock__GetSizePlusPadding(const MemBlock*) { return 0; }
int MemHeap__IsLowWaterTracked(MemHeap*) { return 1; }
void MemHeap__ResetLowWaterMark(MemHeap*) {}
void MemHeap__Check(MemHeap*) {}
int MemHeap__IsValid(MemHeap*) { return 1; }
void MemDebugStub(void*) {}
}
