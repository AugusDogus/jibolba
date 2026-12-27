// Functions of the console's C library and of its compiler that the host does not have, or has with other results.
#include "game/functions.h"
#include "rand.h"
#include <ctype.h>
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
#ifndef _WIN32
void strlwr(char* s) { for (; *s; s++) *s = tolower((unsigned char)*s); }
#endif
}
