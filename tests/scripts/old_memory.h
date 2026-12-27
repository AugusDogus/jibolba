// Enemies whose first phase is what the console's memory held before them. old_memory.py finds them in an image of the reference and says what that means.
// Only in programs that are linked with the logged units of the game (scripts.cmake).
#pragma once
#include <string>

// Takes N,N=P,...: the enemy with CActor::serial N finds P in its phase, -1 without a P, if it is made at this retrace or later. Returns what is wrong with the list.
std::string OldMemory__Set(const char* list, int retrace);
