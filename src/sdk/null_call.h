#pragma once
// For the files null_*.cpp only. A stub is written as
//     void GXSetCullMode(int mode) { NULL_CALL(mode); }
// between NULL_FUNCTIONS_BEGIN and NULL_FUNCTIONS_END. It must be declared in a header of the game: another type or a missing declaration is an error.
#include "game/functions.h"
#include "math/color.h"
#include "null_functions.h"

struct NullCall {
    const char* name;
    long long calls;
    NullCall* next;                 // of the stubs that were called
};

struct NullArgument {               // one argument as text
    char text[72];
    NullArgument(int value);
    NullArgument(unsigned value);
    NullArgument(double value);
    NullArgument(const void* value);        // only whether it is null, so that two runs print the same
    NullArgument(const char* value);        // in quotes
    NullArgument(char* value) : NullArgument((const void*)value) {}
    NullArgument(Color value);
    template <typename R, typename... A> NullArgument(R (*value)(A...)) : NullArgument((const void*)value) {}
};

void NullCall__First(NullCall* call, int count, const NullArgument* arguments);
template <typename... A> __attribute__((noinline, cold)) void NullCall__First(NullCall* call, A... arguments)
{
    const NullArgument texts[] = { NullArgument(0), NullArgument(arguments)... };
    NullCall__First(call, (int)sizeof...(A), texts + 1);
}

// The counter needs no constructor: the constructors of the game may already call these functions.
#define NULL_CALL(...) \
    do { \
        static constinit NullCall sCall = { __func__, 0, 0 }; \
        if (sCall.calls++ == 0) NullCall__First(&sCall __VA_OPT__(,) __VA_ARGS__); \
    } while (0)

#define NULL_FUNCTIONS_BEGIN \
    _Pragma("clang diagnostic push") _Pragma("clang diagnostic error \"-Wmissing-prototypes\"") \
    _Pragma("clang attribute push(__attribute__((weak)), apply_to = function)") extern "C" {
#define NULL_FUNCTIONS_END } _Pragma("clang attribute pop") _Pragma("clang diagnostic pop")
