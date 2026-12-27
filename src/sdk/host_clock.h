#pragma once
// The clock by which a player sees and hears the game, and waiting for it. The game itself has the counted clock of os_time.h.
#include <SDL3/SDL_timer.h>
#include <chrono>

namespace host_clock {
constexpr long long kMillisecond = 1000000;

// The steady clock, in nanoseconds.
inline long long Now() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// One sleep. Some systems wake the thread up to a millisecond or two late.
inline void SleepAbout(long long time)
{
    long long left = time - Now();
    if (left > 0) SDL_DelayNS(left);
}

// To within a few microseconds. SDL_DelayPrecise wakes at every millisecond on the way, so it only gets the end of the wait.
inline void SleepUntil(long long time)
{
    SleepAbout(time - 2 * kMillisecond);
    long long left = time - Now();
    if (left > 0) SDL_DelayPrecise(left);
}
}
