#include "dvd_callbacks.h"
#include "dvd.h"
#include "vi.h"
#include <deque>

namespace {
struct Callback {
    CallbackSource source;
    const void* about;
    int result;
    long long due;
    std::function<void(int)> run;
};
std::deque<Callback> sCallbacks;
long long sWaits;
int sInterrupts;        // depth of the functions that run as interrupts
FILE* sLog;

void Run(Callback& callback, int result)
{
    InterruptScope scope;
    callback.run(result);
}

void RunFirst()
{
    Callback callback = std::move(sCallbacks.front());
    sCallbacks.pop_front();
    DiscLog__Write("callback", callback.source == CallbackSource::kAram ? "aram" : Disc__NameOf(callback.about), 0, 0, callback.result);
    Run(callback, callback.result);
}
}

InterruptScope::InterruptScope() { sInterrupts++; }
InterruptScope::~InterruptScope() { sInterrupts--; }
bool InterruptScope::IsActive() { return sInterrupts != 0; }

WaitingCall::WaitingCall() { sWaits++; }
WaitingCall::~WaitingCall()
{
    while (!sInterrupts && !sCallbacks.empty() && sCallbacks.front().due <= sWaits) RunFirst();
}

void Callbacks__Add(CallbackSource source, const void* about, int result, int waits, std::function<void(int)> run)
{
    sCallbacks.push_back({ source, about, result, sWaits + waits, std::move(run) });
}

void Callbacks__RunAll()
{
    while (!sInterrupts && !sCallbacks.empty()) RunFirst();
}

void Callbacks__Cancel(const void* about, int result)
{
    // A callback may change the list, so the search begins anew after each.
    for (size_t i = 0; i < sCallbacks.size();) {
        if (sCallbacks[i].about != about) { i++; continue; }
        Callback callback = std::move(sCallbacks[i]);
        sCallbacks.erase(sCallbacks.begin() + i);
        Run(callback, result);
        i = 0;
    }
}

bool Callbacks__RunNextOf(CallbackSource source)
{
    for (size_t i = 0; i < sCallbacks.size(); i++) {
        if (sCallbacks[i].source != source) continue;
        Callback callback = std::move(sCallbacks[i]);
        sCallbacks.erase(sCallbacks.begin() + i);
        Run(callback, callback.result);
        return true;
    }
    return false;
}

long long Callbacks__Waits() { return sWaits; }

void DiscLog__Open(FILE* file)
{
    sLog = file;
    if (sLog) setvbuf(sLog, 0, _IOLBF, 0);      // the tests leave with _exit
}

void DiscLog__Write(const char* what, const char* name, int offset, unsigned length, int result)
{
    if (sLog) fprintf(sLog, "%lld\t%lld\t%s\t%s\t%d\t%u\t%d\n", gRetraces, sWaits, what, name, offset, length, result);
}
