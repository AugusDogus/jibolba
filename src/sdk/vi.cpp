// The video library: no picture yet, only the count of the retraces and the callback of the game.
#include "game/functions.h"
#include "vi.h"

long long gRetraces;
extern "C" {
static void (*sRetrace)();
void VISetPreRetraceCallback(void* f) { sRetrace = (void (*)())f; }
extern "C" S32 gLoadingScreenOn;
void VIWaitForRetrace()
{
    gRetraces++;
    if (sRetrace) sRetrace();
    if (gLoadingScreenOn) Fade__UpdateAll();        // in place of the drawing thread of the loading screen
}
}
