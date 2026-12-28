#ifndef PORT_ARENA_H
#define PORT_ARENA_H
// The memory of the game's heaps: one block with a fixed size, there before the first constructor runs. Script cells count from its start.
enum { kArenaSize = 0x20000000 };
extern "C" char gArena[kArenaSize];
// Whether an object of the heap was deleted. Only as long as its memory has not been used again, which takes a while (data/heap_blocks.cpp): for the address of an actor in
// a script that asks for something in the moments after his end. The console finds what is left of him there.
extern "C" int Heap__IsFreed(const void* object);
#endif
