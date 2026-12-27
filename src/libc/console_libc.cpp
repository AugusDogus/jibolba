// Functions of the console's C library and of its compiler that the host does not have, or has with other results.
#include "game/functions.h"
#include "rand.h"
#include <ctype.h>
#include <stdarg.h>

U32 gRandNext = 1;
extern "C" {
int Game__Rand() { return (gRandNext = gRandNext * 1103515245 + 12345) & 0x7FFFFFFF; }
long long __ashldi3(long long v, ...) { va_list a; va_start(a, v); int n = va_arg(a, int); va_end(a); return v << n; }
#ifndef _WIN32
void strlwr(char* s) { for (; *s; s++) *s = tolower((unsigned char)*s); }
#endif
}
