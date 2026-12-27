#pragma once
// The converter of the chunks as the port and its tests use it. The game's loader calls it through port/chunk_converter.h.
#include "port/chunk_converter.h"
#include <string>
#include <vector>

// The highest number by which a chunk names an item of another chunk that has to be loaded before it.
struct ChunkUse {
    int type;                           // ChunkType, or kLevelMaterials. kChunkSceneTree: the children of the root
    U32 number;
    U32 at;                             // the place of the number in the chunk
    int item;                           // the item that has it, -1 for none
};
enum { kLevelMaterials = 0x10000 };     // the materials of the level, not those of the same file

struct ConvertedChunk {
    std::vector<U8> data;               // the block with the structures of this computer; empty after a fault
    std::vector<ChunkRun> runs;         // what became of each byte of the chunk
    std::vector<ChunkUse> uses;         // one for each type
    std::string fault;                  // empty: good. Else what is wrong and where; nothing of the chunk can be used then
};

// Converts a chunk of `size` bytes. Every byte that is read, and every offset, count and number that leads to a place in the same chunk, is
// checked first: a damaged chunk, or one of another game, gives a fault and never a wrong access. Of the
// numbers of items in other chunks, those that the loaders use at once are in `uses`; the ones that are used later in the game are not checked.
ConvertedChunk Chunk__Convert(int type, const char* data, U32 size);

// What is wrong with the heads in a database file (.dbl, .dbu, .cut, .dba), "" if every chunk is whole. It does not look into the chunks.
std::string Database__FindFault(const char* data, U32 size);
// For the loader, before it reads the first head: reports such a fault as that of a chunk.
void Database__CheckFile(const char* name, const char* data, int size);

// What the chunks of a type hold ("models"), or 0 if the loader of the game knows no such type or the converter cannot convert it.
const char* Chunk__TypeName(int type);

// Called when a file that the game loads, or a chunk of it, cannot be used. If it returns, the game goes on without it. Without a function
// (0, as at the start) the message goes to stderr and the program ends.
extern void (*gChunkFault)(const char* message);
