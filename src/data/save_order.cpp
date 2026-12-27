// The byte order of the records in a saved game (port/save_order.h).
#include "port/save_order.h"
#include "cell.h"
#include "heap_blocks.h"

#define RUN(size, count) { size, count },
#define SAVE_LAYOUT(T, size, runs) const SaveRun SaveLayout<T>::kRuns[] = { runs { 0, 0 } };
#include "port/save_layouts.inc"

const SaveRun kSaveWord[] = { { 4, 1 }, { 0, 0 } };

// The first bytes of the arena belong to no object, so 0x80000000 is a number.
int SaveCell__IsAddress(U32 cell)
{
    return (cell > kCellHeap && cell - kCellHeap < HeapBlocks::Top()) || (cell >= kCellOutside && cell - kCellOutside < (U32)gOutsideCount);
}

void SaveOrder__TurnWords(void* data, int count)
{
    SaveRun runs[] = { { 4, 0 }, { 0, 0 } };
    for (char* p = (char*)data; count > 0; count -= runs[0].count, p += 4 * runs[0].count) {
        runs[0].count = count < 0xFFFF ? count : 0xFFFF;
        SaveOrder__Turn(p, runs);
    }
}

void SaveOrder__Turn(void* data, const SaveRun* runs)
{
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    U8* p = (U8*)data;
    for (; runs->size; p += runs->size * runs->count, runs++) {
        if (runs->size == 2) for (int i = 0; i < runs->count; i++) { U16 v; memcpy(&v, p + 2 * i, 2); v = __builtin_bswap16(v); memcpy(p + 2 * i, &v, 2); }
        if (runs->size == 4) for (int i = 0; i < runs->count; i++) { U32 v; memcpy(&v, p + 4 * i, 4); v = __builtin_bswap32(v); memcpy(p + 4 * i, &v, 4); }
    }
#endif
}
