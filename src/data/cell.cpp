// Script cells for addresses outside of the arena (port/script_cell.h): statics and functions get a number when they are first used.
#include "game/functions.h"
#include "cell.h"
#include <map>
#include <stdio.h>
#include <stdlib.h>

enum { kMaxOutside = 1 << 16 };
static const void* sList[kMaxOutside];
int gOutsideCount;
// Made at the first use, because the game's constructors already ask for cells.
static std::map<const void*, U32>& Cells() { static std::map<const void*, U32> cells; return cells; }

U32 ScriptCell__FromOutside(const void* p)
{
    std::map<const void*, U32>::iterator it = Cells().find(p);
    if (it != Cells().end()) return it->second;
    if (gOutsideCount == kMaxOutside) { fprintf(stderr, "The table of script cells is full: %d addresses outside of the arena, the last one is %p.\n", kMaxOutside, p); abort(); }
    U32 cell = kCellOutside + gOutsideCount;
    sList[gOutsideCount++] = p;
    Cells()[p] = cell;
    return cell;
}
void* ScriptCell__Outside(U32 cell)
{
    U32 i = cell - kCellOutside;
    if (i >= (U32)gOutsideCount) { fprintf(stderr, "Script cell %08X stands for no address: only %d are known.\n", cell, gOutsideCount); abort(); }
    return (void*)sList[i];
}
