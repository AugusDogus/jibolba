#ifndef PORT_CHUNK_CONVERTER_H
#define PORT_CHUNK_CONVERTER_H
// The chunks of the .dbl files come from the disc in the layout of the console: pointers of 4 bytes, mostly big-endian. Before a chunk is given
// to its loader it is converted into a new block with the structures of the host. The loaders of the game then run as they are: a pointer
// member still holds the offset or the item number that the loader turns into a pointer, only counted in the new block.
#include "game/files.h"

// The converted chunk; chunk->size becomes its size. The block belongs to `owner` and is freed with it.
char* Chunk__ToHost(DatabaseFile* owner, DatabaseChunk* chunk, const char* data);
// Checks the heads of a database file and of its chunks before the first of them is read. Reports a fault as Chunk__ToHost does.
void Database__CheckFile(const char* name, const char* data, int size);
// A loaded table is asked for an item that it does not have. Reports a fault as Chunk__ToHost does.
void Database__ReportMissingItem(const DatabaseTable* table, int index);
// Frees the blocks of a file.
void Chunk__FreeBlocks(DatabaseFile* owner);
// Frees the last converted chunk, which its loader has copied or dropped.
void Chunk__Discard(DatabaseFile* owner);

// For the tests: what became of the bytes of a chunk.
struct FileMember;
struct ChunkRun {
    U32 from, to;                   // place in the chunk and in the new block
    const FileMember* members;      // of a structure, or 0 for an array:
    U32 size, count;                // elements of 1, 2 or 4 bytes; size 0: words that are links
};
extern void (*gChunkConverted)(DatabaseChunk* chunk, const char* data, const ChunkRun* runs, int count);
#endif
