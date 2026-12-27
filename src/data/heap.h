#pragma once
// The memory of the game: what port/arena.h, MemAlloc and the operators new and delete of its units stand on, and the stacks of its threads.
#include "port/types.h"

extern S32 gLiveBytes;          // bytes of both heaps in use, as they were asked for
// The value of new memory. Memory that the game reads before it has written it is then the same on every system and in every run.
// 0 to 255, or -1 for whatever was there.
extern int gHeapFill;
// Bytes of freed memory that wait before the oldest of it is used again: 0, and a quarter of the arena under AddressSanitizer, which then reports a late
// access. Scripts of the game keep addresses of deleted actors and compare them, so this can change its course.
extern U32 gHeapWaiting;

// Prints the use of both heaps, of the stacks and of the arena, with the high-water marks, and the size of the table of script cells.
void Heap__Report();
// Looks at every block and at every stack. Stops the program with a message if one was damaged.
void Heap__Check();

// The stacks of everything that runs code of the game: its first thread, its other threads and its tasks. They lie in the arena, because scripts
// hold addresses of objects on them (port/script_cell.h). A stack of the host has to be used for nothing that calls the game.
enum { kGameStackSize = 256 * 1024 };
// The lowest address of a new stack, aligned to 16. The name is for messages and is not copied.
char* GameStack__Take(U32 size, const char* name);
void GameStack__Release(char* stack);
// Bytes of a stack that were used at the deepest.
U32 GameStack__MostUsed(const char* stack);
// Stops the program with a message if a stack was used up to its end. Cheap: for every switch away from it.
void GameStack__Check(const char* stack);
