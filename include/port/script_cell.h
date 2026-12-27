#ifndef PORT_SCRIPT_CELL_H
#define PORT_SCRIPT_CELL_H
// The values of the script machine have 32 bits, also here: a script may hand the address of three variables in a row to a native as a Vec3f*,
// and the saved state is a copy of the cells. A pointer in a cell is
//   0x80000000 + offset    memory of the game's heap (port/arena.h)
//   0xF0000000 + number    anything outside of it: constants, statics, functions, objects on the C++ stack; numbered when they are first used
//   any other value        a number: events carry numbers in their data pointer. -1 stays -1.
// The first range is that of the console, so that no small number is taken for an object.
#include "port/arena.h"

enum { kCellHeap = 0x80000000u, kCellOutside = 0xF0000000u };
U32 ScriptCell__FromOutside(const void* p);
void* ScriptCell__Outside(U32 cell);

static inline U32 ScriptCell__From(const void* p)
{
    unsigned long long v = (unsigned long long)p, offset = v - (unsigned long long)gArena;
    if (offset < kArenaSize) return kCellHeap + (U32)offset;
    if (v + 0x80000000ull < 0x180000000ull) return (U32)v;
    return ScriptCell__FromOutside(p);
}
static inline void* ScriptCell__Pointer(U32 cell)
{
    if (cell >= kCellHeap && cell - kCellHeap < kArenaSize) return gArena + (cell - kCellHeap);
    if (cell >= kCellOutside && cell < kCellOutside + 0x1000000u) return ScriptCell__Outside(cell);
    return (void*)(long long)(int)cell;
}

// (int)(ScriptBits)pointer: the cell of a pointer.
struct ScriptBits {
    U32 cell;
    ScriptBits(const void* p) : cell(ScriptCell__From(p)) {}
    ScriptBits(U32 cell) : cell(cell) {}
    operator int() const { return cell; }
};
// A value from the stack of a script: an int, or with a cast the pointer that it stands for.
struct ScriptValue {
    S32 cell;
    ScriptValue(int cell) : cell(cell) {}
    operator int() const { return cell; }
    template <class T> operator T*() const { return (T*)ScriptCell__Pointer(cell); }
};
static inline float ScriptCell__Bits(const void* p)
{
    U32 cell = ScriptCell__From(p);
    float f;
    __builtin_memcpy(&f, &cell, 4);
    return f;
}
#define PORT_CELL_OF(p) ((int)ScriptCell__From(p))
#define PORT_PTR(T, v) ((T*)ScriptCell__Pointer((U32)(v)))
#define PORT_CELL(T, c) PORT_PTR(T, *(U32*)&(c))
#define PORT_SET_CELL(T, c, p) (*(U32*)&(c) = ScriptCell__From(p))
#define PORT_BITS(p) ScriptCell__Bits(p)
#define PORT_FN(F, v) ((F)ScriptCell__Pointer((U32)(v)))
#define PORT_FN_ADDR(f) (ScriptBits)(const void*)(f)
#endif
