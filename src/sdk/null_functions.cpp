// Functions of the console's libraries that nothing here implements yet: they count their calls and return 0. They are weak, so a real function of
// the same name in another file takes the place of the one here; its line in null_functions.inc can then go.
#include "null_functions.h"
#include <stdio.h>

#if defined(__x86_64__) && !defined(_WIN32)
struct NullResult { long long integer; double decimal; };       // comes back in rax and xmm0, so a caller that expects a float gets 0, too
#else
typedef long long NullResult;
#endif
struct NullCount { const char* name; int calls; };

#define NULL_FUNCTION(name) static NullCount sCount_##name = { #name, 0 }; \
    extern "C" __attribute__((weak)) NullResult name() { sCount_##name.calls++; return NullResult(); }
#include "null_functions.inc"
#undef NULL_FUNCTION

static NullCount* const kCounts[] = {
#define NULL_FUNCTION(name) &sCount_##name,
#include "null_functions.inc"
#undef NULL_FUNCTION
};

extern "C" {
__attribute__((weak, aligned(16))) char GXNtsc480IntDf[1024], GXMpal480IntDf[1024], GXPal528IntDf[1024], GXWGFifo[1024], __GDCurrentDL[1024];
}

void NullFunctions__Report()
{
    printf("functions without a body that were called:");
    for (NullCount* c : kCounts) if (c->calls) printf(" %s %d", c->name, c->calls);
    printf("\n");
}
