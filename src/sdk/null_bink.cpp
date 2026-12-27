// Bink: no movie opens, and the game goes on as after its end.
#include "null_call.h"

NULL_FUNCTIONS_BEGIN
void RADSetMemory(void* (*alloc)(int size), int (*free)(void* memory)) { NULL_CALL(alloc, free); }
int BinkSetSoundSystem(void* open, void* memory) { NULL_CALL(open, memory); return 0; }
void BinkOpenNGCSound() { NULL_CALL(); }
struct Bink* BinkOpen(const char* path, int flags) { NULL_CALL(path, flags); return 0; }
void BinkClose(struct Bink* movie) { NULL_CALL(movie); }
int BinkSetVolume(void* movie, int track, int volume) { NULL_CALL(movie, track, volume); return 0; }
int BinkDoFrame(void* movie) { NULL_CALL(movie); return 0; }
int BinkCopyToBuffer(void* movie, void* to, int pitch, int height, int x, int y, int format) { NULL_CALL(movie, to, pitch, height, x, y, format); return 0; }
int BinkNextFrame(void* movie) { NULL_CALL(movie); return 0; }
int BinkWait(void* movie) { NULL_CALL(movie); return 0; }
NULL_FUNCTIONS_END
