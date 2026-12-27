// Counts how often each function of the game is entered in one retrace: tests/scripts/counts.sh. Only in a build with -finstrument-functions,
// in which the compiler calls the first function here at every entry, also of what it has inlined.
#include "port/arena.h"
#include "sdk/vi.h"
#include "call_counts.h"
#include <stdint.h>
#include <stdio.h>

int gCountedRetrace = -1;
namespace {
enum { kSlots = 1 << 15 };              // the game has about 11,000 functions
struct Slot { uintptr_t function; long long calls; } sSlots[kSlots];
}
#define PLAIN __attribute__((no_instrument_function, no_sanitize("address", "undefined")))
extern "C" {
PLAIN void __cyg_profile_func_enter(void* function, void*)
{
    if (gRetraces != gCountedRetrace) return;
    uintptr_t f = (uintptr_t)function;
    for (uintptr_t i = f >> 2;; i++) {
        Slot& s = sSlots[i % kSlots];
        if (s.function && s.function != f) continue;
        s.function = f;
        s.calls++;
        return;
    }
}
PLAIN void __cyg_profile_func_exit(void*, void*) {}
}
// Addresses count from gArena, whose place nm tells.
bool CallCounts__Write(const char* path)
{
    FILE* f = fopen(path, "w");
    if (!f) return false;
    for (const Slot& s : sSlots) if (s.function) fprintf(f, "%lld %lld\n", (long long)(s.function - (uintptr_t)gArena), s.calls);
    return !fclose(f);
}
