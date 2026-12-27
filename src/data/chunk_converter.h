#pragma once
// The converter of the chunks as the port and its tests use it. The game's loader calls it through port/chunk_converter.h.
#include "port/chunk_converter.h"
#include <string>
#include <vector>

struct ConvertedChunk {
    std::vector<U8> data;               // the block with the structures of this computer; empty after a fault
    std::vector<ChunkRun> runs;         // what became of each byte of the chunk
    std::string fault;                  // empty: good. Else what is wrong and where; nothing of the chunk can be used then
};

// Converts a chunk of `size` bytes. Every byte that is read, and every offset, count and number that leads to a place in the same chunk, is
// checked first: a damaged chunk, or one of another game, gives a fault and never a wrong access. Numbers of items of other chunks are not checked.
ConvertedChunk Chunk__Convert(int type, const char* data, U32 size);

// What the chunks of a type hold ("models"), or 0 if the loader of the game knows no such type or the converter cannot convert it.
const char* Chunk__TypeName(int type);

// Called when a chunk of a file that the game loads cannot be used. If it returns, the game goes on without the chunk. Without a function
// (0, as at the start) the message goes to stderr and the program ends.
extern void (*gChunkFault)(const char* message);
