#pragma once
bool DiscChunks__Test();                                    // every chunk of the disc there and back; false if one has more differences than are known
void DiscChunks__Watch();                                   // keeps what is converted from now on, for the comparison
void DiscChunks__Compare(const char* image);                // the loaded chunks against a memory dump of the reference
void DiscChunks__Seeds(const char* image, int retrace);     // random numbers and clock of such a dump
