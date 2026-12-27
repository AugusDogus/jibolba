// Script cells for addresses outside of the arena (port/script_cell.h): constants, statics and functions get a number when they are first used.
// There is a limited number of them in a program, so the table stops growing. Everything that comes and goes has to lie in the arena: the memory
// of the heap and the stacks of the game (heap.h). Any other address would leave a number behind that soon stands for something else.
#include "game/functions.h"
#include "cell.h"
#include "heap_blocks.h"
#include <stdio.h>
#include <stdlib.h>

namespace {
enum { kMaxOutside = 1 << 14, kSlots = kMaxOutside * 2 };
const void* sAddresses[kMaxOutside];
U32 sSlots[kSlots];             // hash table of the addresses: number + 1, or 0. It is ready before the first constructor runs.

U32 SlotOf(const void* p) { return (U32)((unsigned long long)p * 0x9E3779B97F4A7C15ull >> 49) % kSlots; }
}
int gOutsideCount;

U32 ScriptCell__FromOutside(const void* p)
{
    U32 slot = SlotOf(p);
    for (; sSlots[slot]; slot = (slot + 1) % kSlots) if (sAddresses[sSlots[slot] - 1] == p) return kCellOutside + sSlots[slot] - 1;
    // A test program that calls the game on the stack of the host gets a number for everything.
    char here;
    if (HeapBlocks::Owns(&here) && !Program__Owns(p)) {
        fprintf(stderr, "The address %p cannot become a script cell: it is neither in the game's arena nor a constant, static or function of the program."
            " Memory for scripts has to come from the game's heap or from a stack in the arena (src/data/heap.h).\n", p);
        abort();
    }
    if (gOutsideCount == kMaxOutside) {
        fprintf(stderr, "The table of script cells is full: %d constants, statics and functions, the last one is %p. Make kMaxOutside in src/data/cell.cpp larger.\n", kMaxOutside, p);
        abort();
    }
    sAddresses[gOutsideCount++] = p;
    sSlots[slot] = gOutsideCount;
    return kCellOutside + gOutsideCount - 1;
}
void* ScriptCell__Outside(U32 cell)
{
    U32 i = cell - kCellOutside;
    if (i >= (U32)gOutsideCount) {
        fprintf(stderr, "The script cell %08X stands for no address: the table has %d. The value was damaged, or it comes from another run of the program.\n", cell, gOutsideCount);
        abort();
    }
    return (void*)sAddresses[i];
}
const void* ScriptCell__OutsideAddress(int number) { return sAddresses[number]; }
