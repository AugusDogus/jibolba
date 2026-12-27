#pragma once
// The video interface: the retrace is the clock of the whole port. Tapes, times and comparisons with the reference count in it.
struct _GXRenderModeObj;

extern long long gRetraces;     // retraces since the start

// What comes with a retrace, in this order. Between kRetraceWake and kRetraceShown the game's own callback runs.
enum RetraceStep {
    kRetraceTest,       // the number has just gone up and nothing else has happened: state lines, images, warps, the end of a run
    kRetraceSound,      // the 5 ms ticks of the sound that fall to this retrace
    kRetraceDisc,       // all waiting callbacks of the disc and the auxiliary RAM
    kRetraceWake,       // the threads in VIWaitForRetrace become ready; none of them runs yet
    kRetraceShown,      // Vi__Shown has the new picture
    kRetraceStepCount
};
void Retrace__On(RetraceStep step, void (*function)());     // from now on in every retrace, behind those that the step already has
void Retrace__Run();                                        // one retrace. For the scheduler, when no thread is ready, and for nobody else

// What VIWaitForRetrace does: puts the current thread to sleep until kRetraceWake. Without threads, the retrace comes at once.
extern void (*gWaitForRetrace)();

// What the television shows. A change of the game counts from the first retrace after its VIFlush.
struct VideoOutput {
    const _GXRenderModeObj* mode;
    const void* frameBuffer;
    bool black;
};
const VideoOutput& Vi__Shown();
const VideoOutput& Vi__Next();      // what it shows from the next retrace on
