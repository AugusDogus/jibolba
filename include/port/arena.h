#ifndef PORT_ARENA_H
#define PORT_ARENA_H
// The memory of the game's heaps: one block with a fixed size, there before the first constructor runs. Script cells count from its start.
enum { kArenaSize = 0x20000000 };
extern "C" char gArena[kArenaSize];
#endif
