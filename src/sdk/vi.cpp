// The video library: the retraces, and what is on the screen.
#include "game/functions.h"
#include "dvd_callbacks.h"
#include "vi.h"
#include <stdio.h>
#include <stdlib.h>

long long gRetraces;
extern "C" S32 gLoadingScreenOn;

namespace {
enum { kMaxFunctions = 8 };
struct { void (*functions[kMaxFunctions])(); int count; } sSteps[kRetraceStepCount];
void (*sGameCallback)();
VideoOutput sSet = { 0, 0, true }, sFlushed = sSet, sShown = sSet;

[[noreturn]] void Stop(const char* why)
{
    fprintf(stderr, "Retrace %lld: %s\n", gRetraces, why);
    abort();
}

void RunStep(RetraceStep step) { for (int i = 0; i < sSteps[step].count; i++) sSteps[step].functions[i](); }

void WaitWithoutThreads()
{
    Retrace__Run();
    if (gLoadingScreenOn) Fade__UpdateAll();        // in place of the drawing thread of the loading screen
}
}

void (*gWaitForRetrace)() = WaitWithoutThreads;

void Retrace__On(RetraceStep step, void (*function)())
{
    if (sSteps[step].count == kMaxFunctions) Stop("too many functions for one step of the retrace. Raise kMaxFunctions in src/sdk/vi.cpp.");
    sSteps[step].functions[sSteps[step].count++] = function;
}

void Retrace__Run()
{
    static bool running;
    if (running) Stop("a callback of the retrace waits for the next one, which can never come.");
    running = true;
    gRetraces++;
    RunStep(kRetraceTest);
    RunStep(kRetraceSound);
    RunStep(kRetraceDisc);
    RunStep(kRetraceWake);
    if (sGameCallback) {
        InterruptScope scope;
        sGameCallback();
    }
    sShown = sFlushed;
    RunStep(kRetraceShown);
    running = false;
}

const VideoOutput& Vi__Shown() { return sShown; }
const VideoOutput& Vi__Next() { return sFlushed; }

extern "C" {
void VIInit() {}
unsigned VIGetTvFormat() { return 0; }              // NTSC
void VIConfigure(void* mode) { sSet.mode = (const _GXRenderModeObj*)mode; }
void VISetNextFrameBuffer(void* buffer) { sSet.frameBuffer = buffer; }
void VISetBlack(int black) { sSet.black = black != 0; }
void VIFlush() { sFlushed = sSet; }
void VISetPreRetraceCallback(void (*callback)()) { sGameCallback = callback; }
void VIWaitForRetrace()
{
    WaitingCall call;
    gWaitForRetrace();
}
}
