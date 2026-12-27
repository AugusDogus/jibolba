#pragma once
// The player's disc image as one run of bytes, whatever kind of file it is.
#include <memory>
#include <stddef.h>
#include <string>

struct DiscImage {
    virtual ~DiscImage() {}
    virtual long long Size() = 0;                                       // -1 if it cannot be found out
    virtual bool Read(void* to, long long offset, size_t size) = 0;     // all of it, or false
};

// How the bytes of a file are read. From the start with the C library; the app puts SDL here, which knows the paths of every system (src/shell/app_disc.cpp).
// 0: there is no such file, or it may not be read.
extern std::unique_ptr<DiscImage> (*gOpenFile)(const std::string& path);

// Reads packed images: .rvz, .wia, .ciso, .gcz and more. 0 (as at the start) if the program has no library for them; src/shell/packed_image.cpp has one.
// Gives 0 for a file that it does not know, and writes a word about the reason into `problem`.
extern std::unique_ptr<DiscImage> (*gUnpackImage)(std::unique_ptr<DiscImage> file, std::string* problem);
