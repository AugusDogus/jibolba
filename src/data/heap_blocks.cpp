#include "heap_blocks.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if __has_feature(address_sanitizer)
#include <sanitizer/asan_interface.h>
#define POISON(p, n) __asan_poison_memory_region(p, n)
#define UNPOISON(p, n) __asan_unpoison_memory_region(p, n)
// Bytes behind each block that nobody may touch
enum { kGuard = 32 };
#else
#define POISON(p, n)
#define UNPOISON(p, n)
enum { kGuard = 0 };
#endif
// Bytes of freed memory that wait before the oldest of it is used again. Scripts of the game keep addresses of deleted actors and compare them with those of new ones.
// If an address came back soon, the size of any structure would decide about the course of the game. AddressSanitizer finds late accesses in it, too.
enum { kWaiting = kArenaSize / 4 };

enum { kArenaAlign = 0x1000 };         // more than that is not possible in every format of object files
alignas(kArenaAlign) char gArena[kArenaSize];

// The heads are poisoned for everybody but the functions here.
#pragma clang attribute push(__attribute__((no_sanitize("address"))), apply_to = function)
namespace HeapBlocks {
Use gUse[kOwners];

namespace {
enum { kUnit = 16, kEnd = kArenaSize - kUnit };
enum State { kFree = 0xF1, kUsed = 0xA5, kWaits = 0xE7, kLast = 0xCC };

struct Head {                   // in front of the memory of a block
    U32 room;                   // bytes up to the next head, a multiple of kUnit
    U32 before;                 // room of the block in front of this one
    U32 size;                   // bytes that were asked for
    U8 state;
    U8 ownerAndAlign;           // owner * 32 + log2 of the alignment
    U16 check;
};
static_assert(sizeof(Head) == kUnit);
// A place in the arena is an offset. That of a block is the one of its memory; 0 is none.
struct Links { U32 next, prev; };       // in the memory of a free block

// Free blocks by size in units: up to 15 one list for each size, then 16 lists for each power of two.
enum { kFine = 16, kCoarse = 23 };
U32 gLists[kCoarse][kFine];
U32 gFineUsed[kCoarse], gCoarseUsed;    // a bit for each list that is not empty
U32 gWaitingFirst, gWaitingLast, gWaitingBytes;
U32 gExtent, gMostExtent;
bool gReady;

Head* At(U32 block) { return (Head*)(gArena + block) - 1; }
Links* LinksAt(U32 block) { return (Links*)(gArena + block); }
U32 Behind(U32 block) { return block + At(block)->room + kUnit; }

U16 CheckOf(U32 block)
{
    const Head* h = At(block);
    U32 sum = block ^ h->room * 0x9E3779B1u ^ h->before * 0x85EBCA77u ^ h->size * 0xC2B2AE3Du ^ (h->state << 8 | h->ownerAndAlign) * 0x27D4EB2Fu;
    return (U16)(sum ^ sum >> 16);
}
void Seal(U32 block) { At(block)->check = CheckOf(block); }

const char* const kOwnerNames[kOwners + 5] = { "main heap", "virtual heap", "stacks", "?", "?", "?", "?", "?" };
[[noreturn]] void Damaged(U32 block, U32 before)
{
    const Head* h = At(block);
    fprintf(stderr, "The game's heap is damaged: the head of the block at arena + 0x%X is wrong (%08X %08X %08X %02X %02X %04X).", block, h->room, h->before, h->size,
        h->state, h->ownerAndAlign, h->check);
    if (before) fprintf(stderr, " Most likely somebody wrote behind the block in front of it, at arena + 0x%X with %u bytes (%s).", before, At(before)->size, kOwnerNames[At(before)->ownerAndAlign >> 5]);
    fprintf(stderr, " The sanitizer build (JIBOLBA_SANITIZE) shows the place of the write.\n");
    abort();
}
void Verify(U32 block, U32 before = 0) { if (At(block)->check != CheckOf(block)) Damaged(block, before); }

void ListOf(U32 units, U32* coarse, U32* fine)
{
    if (units < kFine) { *coarse = 0; *fine = units; return; }
    U32 log = 31 - __builtin_clz(units);
    *coarse = log - 3;
    *fine = units >> (log - 4) & (kFine - 1);
}
void Link(U32 block)
{
    U32 c, f;
    ListOf(At(block)->room / kUnit, &c, &f);
    *LinksAt(block) = { gLists[c][f], 0 };
    if (gLists[c][f]) LinksAt(gLists[c][f])->prev = block;
    gLists[c][f] = block;
    gFineUsed[c] |= 1u << f;
    gCoarseUsed |= 1u << c;
}
void Unlink(U32 block)
{
    U32 c, f;
    ListOf(At(block)->room / kUnit, &c, &f);
    Links l = *LinksAt(block);
    if (l.next) LinksAt(l.next)->prev = l.prev;
    if (l.prev) LinksAt(l.prev)->next = l.next;
    else if (!(gLists[c][f] = l.next)) {
        gFineUsed[c] &= ~(1u << f);
        if (!gFineUsed[c]) gCoarseUsed &= ~(1u << c);
    }
}

// Writes the head of a block that reaches up to `end`, the memory of the next one.
void SetBlock(U32 block, U32 end, U32 before, State state)
{
    Head* h = At(block);
    *h = { end - kUnit - block, before, 0, (U8)state, 0, 0 };
    Seal(block);
    At(end)->before = h->room;
    Seal(end);
}
void Prepare()
{
    gReady = true;
    POISON(gArena, kArenaSize);
    // The first head lies behind an empty unit: offset 0 is never given out. A last head without memory ends the row.
    U32 first = 2 * kUnit;
    *At(kEnd) = { 0, 0, 0, kLast, 0, 0 };
    SetBlock(first, kEnd, 0, kFree);
    Link(first);
}

// A free block with room at an aligned place; *place becomes that place.
bool Fits(U32 block, U32 room, U32 align, U32* place)
{
    U32 at = (block + align - 1) & ~(align - 1);
    if (at != block && at - block < 2 * kUnit) at += align;         // what is left in front has to be a block, too
    *place = at;
    return at + room <= block + At(block)->room;
}
U32 FindFree(U32 room, U32 align, U32* place)
{
    U32 c, f;
    ListOf(room / kUnit, &c, &f);
    for (int tries = 0; gCoarseUsed >> c;) {
        U32 fine = gFineUsed[c] >> f << f;
        if (!fine) {
            U32 coarse = c + 1 < kCoarse ? gCoarseUsed >> (c + 1) << (c + 1) : 0;
            if (!coarse) return 0;
            c = __builtin_ctz(coarse);
            fine = gFineUsed[c];
        }
        f = __builtin_ctz(fine);
        // Only the first lists can hold blocks that are too small.
        for (U32 block = gLists[c][f]; block && tries < 64; block = LinksAt(block)->next, tries++) if (Fits(block, room, align, place)) return block;
        if (tries >= 64) {      // many small ones: go on with those that fit for certain
            tries = 0;
            U32 c2, f2;
            ListOf((room + align + 2 * kUnit) / kUnit, &c2, &f2);
            if (c2 > c || (c2 == c && f2 > f)) { c = c2; f = f2; }
        }
        if (++f == kFine) { f = 0; if (++c == kCoarse) return 0; }
    }
    return 0;
}

// Makes a block free and joins it with its free neighbours.
void Free(U32 block)
{
    U32 end = Behind(block), before = At(block)->before;
    Verify(end, block);
    if (At(end)->state == kFree) { Unlink(end); end = Behind(end); Verify(end); }
    if (before) {
        U32 front = block - kUnit - before;
        Verify(front);
        if (At(front)->state == kFree) { Unlink(front); block = front; before = At(front)->before; }
    }
    SetBlock(block, end, before, kFree);
    Link(block);
}
void FreeOldest()
{
    U32 block = gWaitingFirst;
    gWaitingFirst = LinksAt(block)->next;
    if (!gWaitingFirst) gWaitingLast = 0;
    gWaitingBytes -= At(block)->room;
    Free(block);
}
// Gives what lies behind `room` bytes of a used block back. It has to be poisoned already.
void Cut(U32 block, U32 room)
{
    Head* h = At(block);
    U32 end = Behind(block);
    if (h->room < room + 2 * kUnit) return;
    U32 rest = block + room + kUnit;
    h->room = room;
    Seal(block);
    SetBlock(rest, end, room, kUsed);
    Free(rest);
}
U32 RoomFor(U32 size) { return size ? (size + kGuard + kUnit - 1) & ~(kUnit - 1) : kUnit + kGuard; }

void Count(Owner owner, int size, int blocks)
{
    Use& use = gUse[owner];
    use.live += size;
    use.blocks += blocks;
    if (use.live > use.most) use.most = use.live;
}
void CountExtent(int bytes) { gExtent += bytes; if (gExtent > gMostExtent) gMostExtent = gExtent; }

U32 BlockOf(const void* memory, const char* what)
{
    U32 block = (U32)((char*)memory - gArena);
    if (!Owns(memory) || block % kUnit) { fprintf(stderr, "%s: %p is no block of the game's heap.\n", what, memory); abort(); }
    if (At(block)->state == kFree || At(block)->state == kWaits) {
        if (At(block)->check == CheckOf(block)) { fprintf(stderr, "%s: the block at arena + 0x%X was freed before.\n", what, block); abort(); }
    }
    Verify(block);
    if (At(block)->state != kUsed) Damaged(block, 0);
    return block;
}
}

bool Owns(const void* memory) { return (unsigned long long)memory - (unsigned long long)gArena < kArenaSize; }

bool IsFreed(const void* memory)
{
    const U32 block = (U32)((const char*)memory - gArena);
    if (!Owns(memory) || block % kUnit || block < 2 * kUnit) return false;
    return (At(block)->state == kWaits || At(block)->state == kFree) && At(block)->check == CheckOf(block);
}

void* Take(U32 size, U32 align, Owner owner)
{
    if (!gReady) Prepare();
    if (align < kUnit) align = kUnit;
    if (size > kArenaSize / 2 || (align & (align - 1)) || align > kArenaAlign) return 0;
    U32 room = RoomFor(size), place, block;
    while (!(block = FindFree(room, align, &place))) {
        if (!gWaitingFirst) return 0;
        FreeOldest();
    }
    Verify(block);
    U32 end = Behind(block), before = At(block)->before;
    Unlink(block);
    if (place != block) {
        SetBlock(block, place, before, kFree);
        Link(block);
        before = At(block)->room;
    }
    SetBlock(place, end, before, kUsed);
    Cut(place, room);
    Head* h = At(place);
    h->size = size;
    h->ownerAndAlign = (U8)(owner << 5 | __builtin_ctz(align));
    Seal(place);
    Count(owner, size, 1);
    CountExtent(h->room + kUnit);
    UNPOISON(gArena + place, size);
    return gArena + place;
}

void Release(void* memory)
{
    U32 block = BlockOf(memory, "free");
    Head* h = At(block);
    Verify(Behind(block), block);
    Count((Owner)(h->ownerAndAlign >> 5), -(int)h->size, -1);
    CountExtent(-(int)(h->room + kUnit));
    POISON(memory, h->room);
    h->state = kWaits;
    Seal(block);
    LinksAt(block)->next = 0;
    if (gWaitingLast) LinksAt(gWaitingLast)->next = block;
    else gWaitingFirst = block;
    gWaitingLast = block;
    gWaitingBytes += h->room;
    while (gWaitingBytes > kWaiting) FreeOldest();
}

bool Resize(void* memory, U32 size)
{
    U32 block = BlockOf(memory, "resize"), room = RoomFor(size);
    Head* h = At(block);
    U32 oldRoom = h->room, oldSize = h->size;
    if (size > kArenaSize / 2) return false;
    if (room > oldRoom) {
        U32 next = Behind(block);
        Verify(next, block);
        if (At(next)->state != kFree || oldRoom + kUnit + At(next)->room < room) return false;
        Unlink(next);
        U32 end = Behind(next);
        h->room = end - kUnit - block;
        At(end)->before = h->room;
        Seal(end);
    }
    h->size = size;
    Seal(block);
    POISON(memory, oldRoom);
    Cut(block, room);
    Count((Owner)(h->ownerAndAlign >> 5), (int)(size - oldSize), 0);
    CountExtent((int)(h->room - oldRoom));
    UNPOISON(memory, size);
    return true;
}

U32 SizeOf(const void* memory) { return At(BlockOf(memory, "size"))->size; }
U32 AlignOf(const void* memory) { return 1u << (At(BlockOf(memory, "align"))->ownerAndAlign & 31); }
U32 Extent() { return gExtent; }
U32 MostExtent() { return gMostExtent; }
U32 Top()
{
    if (!gReady) return 0;
    U32 last = kEnd - kUnit - At(kEnd)->before;
    return At(last)->state == kFree ? last : (U32)kEnd;
}
void FreeWaiting() { while (gWaitingFirst) FreeOldest(); }
void ResetMost(Owner owner) { gUse[owner].most = gUse[owner].live; }

void Check()
{
    if (!gReady) return;
    U32 room = 0, last = 0;
    for (U32 block = 2 * kUnit;; block = Behind(block)) {
        Verify(block, last);
        if (At(block)->before != room) Damaged(block, last);
        if (block == kEnd) return;
        room = At(block)->room;
        last = block;
    }
}
}
#pragma clang attribute pop
