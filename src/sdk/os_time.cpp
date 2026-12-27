// Memory and clock of the operating system library.
#include "game/functions.h"
#include "port/arena.h"
#include "dvd.h"
#include "vi.h"
#include <stdarg.h>
#include <stdio.h>

extern "C" {
static char* sArenaLow = gArena;
void* OSGetArenaLo() { return sArenaLow; }
void* OSGetArenaHi() { return gArena + kArenaSize; }
void OSSetArenaLo(void* p) { sArenaLow = (char*)p; }
char* ARGetBaseAddress() { return 0; }
// The clock of the reference with TAK2_QUERY_CLOCK: 675,675 ticks for a retrace, and at least 5,000 for each question.
long long OSGetTime()
{
    static long long now;
    Dvd__RunCallbacks();
    now += 5000;
    if (now < gRetraces * 675675) now = gRetraces * 675675;
    return now;
}
int OSReport(const char* format, ...) { va_list a; va_start(a, format); int n = vprintf(format, a); va_end(a); return n; }
}
