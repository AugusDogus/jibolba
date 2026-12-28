#pragma once
// What the first thread of a program had to wait for, so that a player's log can say why his game stopped (src/shell/stops.h). Nobody else asks for it.
#include <chrono>

namespace host_waits {
enum Cause { kDisc, kCard, kPipeline, kDrawing, kDriver, kCauseCount };
inline long long gTime[kCauseCount];        // nanoseconds since the start. For the first thread alone, which also runs the game's threads

struct Scope {
    const Cause cause;
    const std::chrono::steady_clock::time_point from = std::chrono::steady_clock::now();
    explicit Scope(Cause c) : cause(c) {}
    Scope(const Scope&) = delete;
    ~Scope() { gTime[cause] += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - from).count(); }
};
}
