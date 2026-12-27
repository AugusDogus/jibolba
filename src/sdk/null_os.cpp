// What the os_*.cpp do not have of OS, and VM.
#include "null_call.h"
#include "game/gx.h"

NULL_FUNCTIONS_BEGIN
void OSInit() { NULL_CALL(); }
void OSResetSystem(int reset, int resetCode, int forceMenu) { NULL_CALL(reset, resetCode, forceMenu); }
int OSGetResetButtonState() { NULL_CALL(); return 0; }
int OSGetSoundMode() { NULL_CALL(); return 0; }
void OSSetSoundMode(int mode) { NULL_CALL(mode); }
void OSTicksToCalendarTime(long long ticks, void* calendar) { NULL_CALL((double)ticks, calendar); }

int OSDisableInterrupts() { NULL_CALL(); return 0; }
int OSEnableInterrupts() { NULL_CALL(); return 0; }
void OSRestoreInterrupts(int enabled) { NULL_CALL(enabled); }

void VMInit(int cacheSize, char* base, int size) { NULL_CALL(cacheSize, base, size); }
void* VMAlloc(void* at, int size) { NULL_CALL(at, size); return 0; }

// Caches of the processor
void DCFlushRange(void* data, unsigned size) { NULL_CALL(data, size); }
void DCFlushRangeNoSync(void* data, unsigned size) { NULL_CALL(data, size); }
void DCInvalidateRange(void* data, unsigned size) { NULL_CALL(data, size); }
void DCStoreRange(void* data, unsigned size) { NULL_CALL(data, size); }
void DCStoreRangeNoSync(char* data, int size) { NULL_CALL(data, size); }
void PPCSync() { NULL_CALL(); }
NULL_FUNCTIONS_END
