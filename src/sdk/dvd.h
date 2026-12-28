#pragma once
// The disc image behind the DVD library, and what the rest of the port asks it for.
#include "dvd_callbacks.h"
#include <string>
#include <vector>

// Opens the player's image and takes the built-in files (dvd_program.cpp) from it. Returns what is wrong with it as a sentence for the player, or "".
std::string Disc__TryOpen(const char* path);
void Disc__Open(const char* path);                      // the same, but leaves the program with the message
const std::string& Disc__Path();                        // of the image
const std::vector<std::string>& Disc__Names();          // all files, in lower case, with /
void Disc__HideMovies();                                // the game then finds none and goes on without, as the reference does
std::vector<char> Disc__Read(const std::string& name);
int Disc__ReadFile(int entry, unsigned offset, void* to, unsigned size);    // bytes read, less than size at the end of the file, -1 if the image cannot be read
void Disc__StartReadingAhead();                         // for a player, whose clock goes on while the game waits for a slow drive (disc_ahead.h)
bool Disc__IsGone();                                    // since such a read, until the image can be read again. The game waits then
std::vector<unsigned char> Disc__ReadProgram(unsigned address, unsigned size);  // from the sections of main.dol; empty if they do not have it
const char* Disc__NameOf(const void* file);             // of an open DvdFileInfo; "?" for a command block without a file
std::string Program__TakeFiles();                       // fills the built-in files; a sentence for the player, or ""

// The audio stream that the drive plays by itself (music, an .adp file). The DVD library sets it, the decoder plays it and sets `finished`.
struct DiscStream {
    int serial;                 // grows with each new stream
    int entry;                  // for Disc__ReadFile
    unsigned offset, length;    // part of the file
    bool prepared;
    bool stopAtEnd;             // else it starts anew at the end
    bool finished;              // the end was played
};
extern DiscStream gDiscStream;

extern int gDiscReads;
extern long long gDiscBytes;
extern long long gDiscTime, gDiscPiecesTime;    // nanoseconds in which the game's thread waited for the image; of these, not for levels but for music, voices, movies and cutscenes
