#include "stops.h"
#include "start/platform.h"
#include <algorithm>
#include <atomic>
#include <string.h>
#include <utility>

namespace {
using platform::ThreadTimes;

struct Moment {
    long long time;
    long long waits[host_waits::kCauseCount];
    ThreadTimes first, drawing;
};
int sFirst = -1;
std::atomic<int> sDrawing = -1;
Moment sBegan;
std::vector<stops::Stop> sStops;

Moment At(long long time)
{
    Moment m;
    m.time = time;
    memcpy(m.waits, host_waits::gTime, sizeof(m.waits));
    m.first = platform::TimesOf(sFirst);
    m.drawing = platform::TimesOf(sDrawing);
    return m;
}
long long Between(long long before, long long now) { return before < 0 || now < 0 ? -1 : now - before; }
}

namespace stops {
void Start() { sFirst = platform::ThisThread(); }

void WatchDrawing()
{
    static thread_local bool done;
    if (done) return;
    done = true;
    sDrawing = platform::ThisThread();
}

void Began(long long time) { sBegan = At(time); }

void Ended(long long retrace, long long time, long long rested)
{
    const long long length = time - sBegan.time - rested;
    if (!sBegan.time || length < kLeast) return;
    const Moment now = At(time);
    Stop s = {};
    s.retrace = retrace;
    s.length = s.rest = length;
    for (int i = 0; i < host_waits::kCauseCount; i++) s.rest -= s.waits[i] = now.waits[i] - sBegan.waits[i];
    s.processor = Between(sBegan.first.waited, now.first.waited);
    s.work = Between(sBegan.first.ran, now.first.ran);
    s.rest = std::max(s.rest - std::max(s.processor, 0ll) - std::max(s.work, 0ll), 0ll);
    s.pages = std::max(Between(sBegan.first.pages, now.first.pages), 0ll);
    s.drawingProcessor = Between(sBegan.drawing.waited, now.drawing.waited);
    s.drawingWork = Between(sBegan.drawing.ran, now.drawing.ran);
    sStops.push_back(s);
}

std::vector<Stop> Take() { return std::exchange(sStops, {}); }
}
