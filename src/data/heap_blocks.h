#pragma once
// The allocator of the game's arena: blocks one behind the other, each with a head of 16 bytes; free neighbours are joined at once, and free
// blocks are found by their size. Where a block lands depends only on the calls before, so it is the same on every system.
// Only the host thread that runs the game may call it.
#include "port/arena.h"
#include "port/types.h"

namespace HeapBlocks {
enum Owner { kMain, kVirtual, kStack, kOwners };

struct Use {                    // of one owner, in bytes that were asked for
    U32 live, blocks;
    U32 most;                   // the high-water mark of `live`
};
extern Use gUse[kOwners];

void* Take(U32 size, U32 align, Owner owner);       // 0 if there is no room
void Release(void* memory);
// Changes the size where the block lies. Making it smaller always works. False: it does not fit there, nothing was changed.
bool Resize(void* memory, U32 size);
bool Owns(const void* memory);                      // whether it is an address in the arena
bool IsFreed(const void* memory);                   // whether a block began there that has been given back, until its memory is used again
U32 SizeOf(const void* memory);
U32 AlignOf(const void* memory);
// The bytes of the arena in use with everything around them, and their high-water mark.
U32 Extent();
U32 MostExtent();
U32 Top();                                          // the offset behind the last block in use: no address of the game lies above it
void FreeWaiting();             // for tests: freed memory can be used again at once, in place of waiting
void ResetMost(Owner owner);
// Looks at every block and stops the program if one is damaged.
void Check();
}
