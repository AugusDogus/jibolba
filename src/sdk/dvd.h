#pragma once
// The disc image behind the DVD library, and what the tests ask it for.
#include <string>
#include <vector>
void Disc__Open(const char* path);                      // leaves the program with a message if the image cannot be read
const std::vector<std::string>& Disc__Names();          // all files, in lower case, with /
std::vector<char> Disc__Read(const std::string& name);
void Dvd__RunCallbacks();                               // the callback of one finished read, if there is one
extern int gDiscReads;
extern long long gDiscBytes;
