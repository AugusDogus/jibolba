// The order of the global constructors changes the game: 11 of 44 levels take another course when it is reversed. The console runs the units from
// the last to the first of config/G2FE78/units.tsv; CMake writes that list into unit_order.inc and links in an order that gives the same.
#include "unit_order.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const char* const kExpected[] = {
#include "unit_order.inc"
};
enum { kUnits = sizeof kExpected / sizeof *kExpected };
// Plain data without a constructor of its own: it is filled while the constructors run.
static const char* sStarted[kUnits + 1];
static int sCount;

extern "C" int UnitOrder__Started(const char* unit)
{
    if (sCount <= kUnits) sStarted[sCount++] = unit;
    return 1;
}

void UnitOrder__Check()
{
    int i = 0;
    while (i < kUnits && i < sCount && !strcmp(sStarted[i], kExpected[i])) i++;
    if (i == kUnits && sCount == kUnits) return;
    fprintf(stderr, "The game's units were started in the wrong order, so the game would run differently from the console. Unit %d is %s, it should be %s "
        "(%d started, %d expected). The link order comes from TAK2_UNITS in CMakeLists.txt.\n",
        i, i < sCount ? sStarted[i] : "missing", i < kUnits ? kExpected[i] : "none", sCount, (int)kUnits);
    fflush(stderr);
    _exit(3);
}
