#pragma once
// Why the game stood still. From one retrace to the next it works for a few milliseconds; when that took kLeast or more, one sees and hears it, and here is what the time went to.
// The waits of the first thread are measured where they are (sdk/host_waits.h), and Linux says how long a thread had to wait for a processor and how often for memory.
#include "sdk/host_clock.h"
#include "sdk/host_waits.h"
#include <vector>

namespace stops {
constexpr long long kLeast = 60 * host_clock::kMillisecond;

struct Stop {                               // times in nanoseconds
    long long retrace;                      // the one that came late
    long long length;
    long long waits[host_waits::kCauseCount];
    long long processor, work;              // that it waited for one, and that it had one; both -1 where the system does not say
    long long rest;                         // everything else. With `pages` it is mostly their time
    long long pages;                        // of memory that had to come from a drive or from the swapped ones
    long long drawingProcessor, drawingWork;        // of the drawing thread in the same time, or -1
};

void Start();                               // on the first thread
void WatchDrawing();                        // on the drawing thread, before each picture
void Began(long long time);                 // the retrace was due then, and the game goes on
void Ended(long long retrace, long long time, long long rested);    // the game has nothing more to do before this retrace; `rested`: so long it was stopped on purpose
std::vector<Stop> Take();                   // since the last call
}
