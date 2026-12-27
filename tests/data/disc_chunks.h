#pragma once
#include "data/chunk_converter.h"
#include "game/files.h"
#include <functional>
#include <string>
#include <vector>

struct DiscChunk {
    std::string file;
    int type;                   // ChunkType
    const char* data;
    U32 size;
};
// Gives `use` each chunk of a database file. False if the file is not a whole database.
bool DiscChunks__Read(const std::string& name, const std::vector<char>& file, const std::function<void(const DiscChunk&)>& use);
// The same for all databases of the disc.
bool DiscChunks__ReadAll(const std::function<void(const DiscChunk&)>& use);

// Puts a converted chunk back into the layout of the console: the first value or link that is not that of the chunk, "" if all are.
std::string DiscChunks__Difference(const DiscChunk& chunk, const ConvertedChunk& here);

bool DiscChunks__Test();                                    // every chunk of the disc there and back; false if one differs
void DiscChunks__Watch();                                   // keeps what is converted from now on, for the comparison
void DiscChunks__Compare(const char* image);                // the loaded chunks against a memory dump of the reference
void DiscChunks__Seeds(const char* image, int retrace);     // random numbers and clock of such a dump
