// The end of a program that the game stops itself, and its random numbers. Maths is in console_math.cpp, text in console_text.cpp.
#include "game/functions.h"
#include "rand.h"
#include <stdio.h>
#include <stdlib.h>

U32 gRandNext = 1;
extern "C" {
// The console's program stopped here with an illegal instruction.
void Port__Stop(const char* file, int line)
{
    fprintf(stderr, "The game stopped at %s:%d: one of its own checks failed there. Saved games are not touched.\n", file, line);
    fflush(stderr);
    abort();
}
int Game__Rand() { return (gRandNext = gRandNext * 1103515245 + 12345) & 0x7FFFFFFF; }
}
