// The .dbl loader's read buffer, and the item tables in the chunks.
#include "game/functions.h"
#include "game/byte_order.h"
#include "game/files.h"
#include "game/array.h"
#if __GNUC__ >= 3
#include "port/chunk_converter.h"
static int gChunkFileSize;          // size of the current chunk in the file
#endif

extern "C" {
// Takes the next chunk header out of the buffer into gDBFileMgr.chunk. *data is the chunk's data.
int Database__ReadChunkHeader(GP(char)* data)
{
#if __GNUC__ >= 3
    // The header can lie at an odd place in the buffer: it is copied first and swapped in the copy.
    DatabaseChunk* chunk = &gDBFileMgr.chunk;
    memcpy(chunk, gDBFileMgr.cur, 0xA);
#else
    DatabaseChunk* chunk = (DatabaseChunk*)gDBFileMgr.cur;
#endif
    if (gSwapDatabase) {
        SwapHeader(chunk->type);
        SwapHeader(chunk->flags);
        SwapHeader(chunk->size);
        SwapHeader(chunk->unk_008);
    }
    unsigned size;
    if (chunk->flags & kChunkAligned) size = chunk->flags & kChunkNamed ? 0x40 : 0x20;
    else size = chunk->flags & kChunkNamed ? 0x2A : 0xA;
#if __GNUC__ >= 3
    memcpy(chunk->name, gDBFileMgr.cur + 0xA, size - 0xA);
#else
    memcpy(&gDBFileMgr.chunk, chunk, size);
#endif
    if (!(gDBFileMgr.flags & kDbFileKeepAlignment) || (size & 0xA)) Database__DiscardBufferBytes(size);
    else Database__SkipBufferBytes(size);
    *data = gDBFileMgr.cur;
#if __GNUC__ >= 3
    gChunkFileSize = gDBFileMgr.chunk.size;
    *data = Chunk__ToHost(gDBFileMgr.firstFile, &gDBFileMgr.chunk, gDBFileMgr.cur);
#endif
    return 1;
}

// Goes on to the next chunk: drops the data of the current one, or leaves it in the buffer.
void Database__FinishChunk(char*)
{
    DBFileMgr* mgr = &gDBFileMgr;
#if __GNUC__ >= 3
    // The loader worked on a converted copy.
    if (mgr->chunk.flags & kChunkDiscard) Chunk__Discard(mgr->firstFile);
    Database__SkipBufferBytes(gChunkFileSize);
#else
    if (mgr->chunk.flags & kChunkDiscard) Database__DiscardBufferBytes(mgr->chunk.size);
    else Database__SkipBufferBytes(mgr->chunk.size);
#endif
}

// Removes bytes at the read position. A compact buffer moves the rest down and can give back its end.
void Database__DiscardBufferBytes(int size)
{
    DBFileMgr* mgr = &gDBFileMgr;
#if __GNUC__ < 3
    if (gDBFileMgr.flags & kDbFileCompact) {
        memcpy(mgr->cur, mgr->cur + size, mgr->available - size);
        DCStoreRangeNoSync(mgr->cur, mgr->available - size);
        if (gDBFileMgr.flags & kDbFileShrink) {
            int used = (mgr->cur - mgr->data) + (mgr->available - size);
            if (used) MemResize(mgr->data, used);
        }
    } else {
        mgr->cur += size;
    }
#else
    mgr->cur += size;           // nothing stays in the buffer
#endif
    gDBFileMgr.available -= size;
}

// Moves the read position and keeps the bytes in the buffer.
void Database__SkipBufferBytes(int size)
{
    DBFileMgr* mgr = &gDBFileMgr;
    mgr->cur += size;
    mgr->available -= size;
}

// Ends a load. `keep`: the buffer belongs to the caller. `empty`: nothing in it is used, so it is freed.
// Otherwise it is cut to the part in use.
int Database__FinishLoadBuffer(int empty, int keep)
{
    if (keep) {
        gDBFileMgr.data = 0;
    } else if (empty == 1) {
        DBFileMgr* mgr = &gDBFileMgr;
        if (mgr->data) MemFree(mgr->data);
        mgr->data = 0;
    } else {
        DBFileMgr* mgr = &gDBFileMgr;
        if (!(mgr->flags & kDbFileShrink)) MemResize(mgr->data, mgr->cur - mgr->data);
    }
    return 1;
}

// Loader of the chunks 0x83 to 0x85 and 0x88 to 0x8B: a table that stays in the buffer.
int Database__LoadPointerTableChunk(DatabaseTable* table, DatabaseChunk* chunk, GP(DatabaseTable)* out, S32* size)
{
    Database__FixupPointerArray(table);
    chunk->flags &= ~kChunkDiscard;
    *out = table;
    *size = chunk->size;
    return 1;
}

// Turns the offsets of a pointer table into addresses.
void Database__FixupPointerArray(DatabaseTable* table)
{
    if (table->flags & kTablePointers) {
        table->flags |= kTableRelocated;
        for (U16 i = 0; i < table->count; i++) table->offsets[i] = (FileBits)table + table->offsets[i];
    }
}

// The same for a table with the other byte order.
void Database__SwapAndFixupPointerArray(DatabaseTable* table)
{
    Swap(table->count);
    Swap(table->flags);
    if (table->flags & kTablePointers) {
        table->flags |= kTableRelocated;
        for (U16 i = 0; i < table->count; i++) table->items[i] = (char*)table + Swapped(table->offsets[i]);
    }
}

// Item of a table; only the low 24 bits of the index count.
void* dblGetItem(DatabaseTable* table, int index)
{
    if (!table) return 0;
    index &= 0xFFFFFF;
#if __GNUC__ >= 3
    if (index >= table->count) {
        Database__ReportMissingItem(table, index);
        return 0;
    }
#endif
    switch (table->flags & (kTablePointers | kTableRecords)) {
    case kTablePointers:
        return table->items[index];
    case kTableRecords: {
        int header = sizeof(DatabaseTable);
        if (table->flags & kTableAligned) header = 16;
        return (char*)table + header + index * table->stride;
    }
    default:
        return 0;
    }
}

}
