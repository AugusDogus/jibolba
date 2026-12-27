// Forced into every unit of the game (-include): its new and delete take memory from the game's heap. The libraries beside it (SDL, the C++
// library) keep theirs, so the operators are not replaced for the whole program.
#ifndef PORT_GAME_NEW_H
#define PORT_GAME_NEW_H
#ifdef __APPLE__
#define GAME_SYMBOL(name) asm("_" name)
#else
#define GAME_SYMBOL(name) asm(name)
#endif
void* operator new(__SIZE_TYPE__) GAME_SYMBOL("Heap_New");
void* operator new[](__SIZE_TYPE__) GAME_SYMBOL("Heap_NewArray");
void operator delete(void*) GAME_SYMBOL("Heap_Delete");
void operator delete[](void*) GAME_SYMBOL("Heap_DeleteArray");
#endif
