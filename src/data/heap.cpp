// The game's heaps in the port: MemAlloc and its relatives, and the operators new and delete of the game's units (port/game_new.h). Both heaps
// of the console share one block of memory (heap_blocks.h), so that a script cell can name any place in it. Each keeps its own count.
#include "game/functions.h"
#include "game/heap.h"
#include "cell.h"
#include "heap.h"
#include "heap_blocks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if __has_feature(memory_sanitizer)
#include <sanitizer/msan_interface.h>
#define NOT_WRITTEN(p, n) __msan_allocated_memory(p, n)        // the fill is only a guard: a read before the first write is still reported
#else
#define NOT_WRITTEN(p, n)
#endif

extern MemHeap* gCurMemPool;
extern MemHeap* gFreeMemPools;
extern MemHeap* gMemPoolList;
void GameStacks__CheckAll();
void GameStacks__Report();

int gHeapFill = 0;
S32 gLiveBytes;

namespace {
HeapBlocks::Owner OwnerOf(const MemHeap* heap) { return heap && heap == gRuntimeInfo.virtualHeap ? HeapBlocks::kVirtual : HeapBlocks::kMain; }

void CountLive() { gLiveBytes = HeapBlocks::gUse[HeapBlocks::kMain].live + HeapBlocks::gUse[HeapBlocks::kVirtual].live; }

void* Allocate(U32 size, U32 align)
{
    void* p = HeapBlocks::Take(size, align, OwnerOf(gCurMemPool));
    if (!p) {
        fprintf(stderr, "The game's heap has no room for %u bytes (alignment %u): %u of %u bytes are in use.%s\n", size, align, HeapBlocks::Extent(), (U32)kArenaSize,
            size > kArenaSize / 2 ? " The size is damaged or was never set." : " Something is not freed, or kArenaSize in port/arena.h is too small.");
        Heap__Report();
        fflush(stdout);
        abort();
    }
    CountLive();
    if (gHeapFill >= 0) memset(p, gHeapFill, size);
    NOT_WRITTEN(p, size);
    return p;
}
}

extern "C" int Heap__IsFreed(const void* object) { return HeapBlocks::IsFreed(object); }
void Heap__Check() { HeapBlocks::Check(); GameStacks__CheckAll(); }
void Heap__Report()
{
    const HeapBlocks::Use *main = &HeapBlocks::gUse[HeapBlocks::kMain], *virt = &HeapBlocks::gUse[HeapBlocks::kVirtual];
    printf("main heap: %.1f MB in %u blocks, at most %.1f MB; virtual heap: %.1f MB in %u blocks, at most %.1f MB\n", main->live / 1e6, main->blocks, main->most / 1e6,
        virt->live / 1e6, virt->blocks, virt->most / 1e6);
    GameStacks__Report();
    printf("arena: %.1f of %.1f MB, at most %.1f MB\n", HeapBlocks::Extent() / 1e6, kArenaSize / 1e6, HeapBlocks::MostExtent() / 1e6);
    printf("script cells for constants, statics and functions: %d\n", gOutsideCount);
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
// Returns 0 for memory that is not from a heap, also for 0, and leaves it alone.
int MemFree(void* memory)
{
    if (!HeapBlocks::Owns(memory)) return 0;
    HeapBlocks::Release(memory);
    CountLive();
    return 1;
}
char* MemResizeAligned(char* memory, int newSize, unsigned align)
{
    U32 size = HeapBlocks::SizeOf(memory);
    if (((AddrBits)memory & (align - 1)) == 0 && HeapBlocks::Resize(memory, newSize)) {
        CountLive();
        if ((U32)newSize > size) {
            if (gHeapFill >= 0) memset(memory + size, gHeapFill, newSize - size);
            NOT_WRITTEN(memory + size, newSize - size);
        }
        return memory;
    }
    char* moved = (char*)Allocate(newSize, align);
    memcpy(moved, memory, size < (U32)newSize ? size : newSize);
    HeapBlocks::Release(memory);
    CountLive();
    return moved;
}
char* MemResize(char* memory, int newSize) { return MemResizeAligned(memory, newSize, HeapBlocks::AlignOf(memory)); }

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
void Heap_Delete(void* memory) { MemFree(memory); }
void Heap_DeleteArray(void* memory) { MemFree(memory); }

// The rest of the arena belongs to the main heap; the virtual one has the size that the game gave it, but may grow beyond it.
int MemHeap__GetFreeBytes(MemHeap* heap)
{
    if (OwnerOf(heap) == HeapBlocks::kMain) return kArenaSize - HeapBlocks::Extent();
    U32 live = HeapBlocks::gUse[HeapBlocks::kVirtual].live;
    return live < heap->size ? heap->size - live : 0;
}
int MemHeap__GetLowWaterMark(MemHeap* heap, S32* leastFree, S32* mostUsed)
{
    U32 most = HeapBlocks::gUse[OwnerOf(heap)].most;
    if (leastFree) *leastFree = most < heap->size ? heap->size - most : 0;
    if (mostUsed) *mostUsed = most;
    return 1;
}
int MemHeap__IsLowWaterTracked(MemHeap*) { return 1; }
void MemHeap__ResetLowWaterMark(MemHeap* heap) { HeapBlocks::ResetMost(OwnerOf(heap)); }
void MemHeap__Check(MemHeap*) { Heap__Check(); }
int MemHeap__IsValid(MemHeap*) { return 1; }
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
void MemDebugStub(void*) {}
}
