// Start, memory, reset and settings of the operating system library.
#include "os_system.h"
#include "game/functions.h"
#include "game/gfx.h"
#include "game/gx.h"
#include "os_thread.h"
#include "port/arena.h"
#include <stdarg.h>
#include <stdio.h>

extern RenderDefaults gRenderDefaults;
bool gResetButton;
bool gStereo = true;
void (*gOnStereo)(bool);

extern "C" {
// The game calls LoadIdleCallback again and again while it loads or saves, and leaves the pointer for it unused. Here it is the place where
// retraces and callbacks can come in the middle of that.
void OSInit()
{
    gRenderDefaults.settings.loadIdle = gRenderSettings.loadIdle = Threads__Poll;
    OSGetCurrentThread();           // makes the first thread
}

static char* sArenaLow = gArena;
void* OSGetArenaLo() { return sArenaLow; }
void* OSGetArenaHi() { return gArena + kArenaSize; }
void OSSetArenaLo(void* p) { sArenaLow = (char*)p; }

int OSReport(const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    int length = vprintf(format, arguments);
    va_end(arguments);
    return length;
}

// reset 0 starts the game again, 1 restarts the console; forceMenu goes to the console's menu. Does not return.
void OSResetSystem(int, int, int forceMenu) { Threads__Leave(forceMenu ? GameEnd::kConsoleMenu : GameEnd::kRestart); }
int OSGetResetButtonState() { return gResetButton; }
int OSGetSoundMode() { return gStereo; }
void OSSetSoundMode(int stereo)
{
    if (gStereo == (stereo != 0)) return;
    gStereo = stereo != 0;
    if (gOnStereo) gOnStereo(gStereo);
}

// The auxiliary memory as an extension of the main one: the game's second heap, which lies in the arena here.
void VMInit(int, char*, int) {}
void* VMAlloc(void* at, int) { return at; }

// Processor and graphics chip see the same memory here.
void DCFlushRange(void*, unsigned) {}
void DCFlushRangeNoSync(void*, unsigned) {}
void DCInvalidateRange(void*, unsigned) {}
void DCStoreRange(void*, unsigned) {}
void DCStoreRangeNoSync(char*, int) {}
void PPCSync() {}
}
