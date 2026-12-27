// The stacks of the game's threads and tasks (heap.h). A stack grows down to its lowest address; the bytes there are a mark that has to stay.
#include "heap.h"
#include "heap_blocks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if __has_feature(address_sanitizer)
#include <sanitizer/asan_interface.h>
#else
#define __asan_poison_memory_region(p, n)
#define __asan_unpoison_memory_region(p, n)
#endif

namespace {
enum { kMaxStacks = 64, kMark = 64, kMarkByte = 0x5C };
struct Stack { const char* low; const char* name; U32 size, mostUsed; };
Stack gStacks[kMaxStacks];
U32 gDeepest;
const char* gDeepestName = "none";

Stack& Find(const char* low)
{
    for (Stack& s : gStacks) if (low && s.low == low) return s;
    fprintf(stderr, "%p is no stack of the game.\n", low);
    abort();
}
// Reads a stack whose frames are poisoned.
__attribute__((no_sanitize("address"))) bool IsAll(const char* p, U32 size, char value)
{
    for (U32 i = 0; i < size; i++) if (p[i] != value) return false;
    return true;
}
}

char* GameStack__Take(U32 size, const char* name)
{
    size = (size + kMark + 15) & ~15;
    char* low = (char*)HeapBlocks::Take(size, 16, HeapBlocks::kStack);
    if (!low) { fprintf(stderr, "There is no room in the game's arena for the stack of %s, %u bytes.\n", name, size); abort(); }
    for (Stack& s : gStacks) {
        if (s.low) continue;
        s = { low, name, size, 0 };
        memset(low, 0, size);
        memset(low, kMarkByte, kMark);
        __asan_poison_memory_region(low, kMark);
        return low;
    }
    fprintf(stderr, "The game has more than %d stacks at once; the last one is for %s. Threads or tasks are not ended, or kMaxStacks in src/data/heap_stack.cpp is too small.\n", kMaxStacks, name);
    abort();
}
void GameStack__Release(char* low)
{
    Stack& s = Find(low);
    GameStack__Check(low);
    U32 used = GameStack__MostUsed(low);
    if (used > gDeepest) { gDeepest = used; gDeepestName = s.name; }
    __asan_unpoison_memory_region(low, s.size);
    HeapBlocks::Release(low);
    s.low = 0;
}
__attribute__((no_sanitize("address"))) U32 GameStack__MostUsed(const char* low)
{
    const Stack& s = Find(low);
    U32 i = kMark;
    while (i < s.size && !low[i]) i++;
    return s.size - i;
}
void GameStack__Check(const char* low)
{
    if (IsAll(low, kMark, kMarkByte)) return;
    const Stack& s = Find(low);
    fprintf(stderr, "The stack of %s is too small: its %u bytes were used up, and memory below it may be damaged. Give it more in the call of GameStack__Take.\n", s.name, s.size);
    abort();
}

void GameStacks__CheckAll() { for (Stack& s : gStacks) if (s.low) GameStack__Check(s.low); }
void GameStacks__Report()
{
    int count = 0;
    for (Stack& s : gStacks) {
        if (!s.low) continue;
        count++;
        U32 used = GameStack__MostUsed(s.low);
        if (used > gDeepest) { gDeepest = used; gDeepestName = s.name; }
    }
    printf("stacks: %d, the deepest was that of %s with %u bytes\n", count, gDeepestName, gDeepest);
}
