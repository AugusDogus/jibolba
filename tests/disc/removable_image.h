#pragma once
// A disc image that can go away and come back, for tests. RemovableImage__Use() before Disc__Open.
#include "sdk/disc_image.h"
#include "sdk/vi.h"
#include <stdio.h>

struct RemovableImage : DiscImage {
    static inline std::unique_ptr<DiscImage> (*sOpen)(const std::string&);
    static inline bool sGone;                       // it cannot be read or opened
    static inline int sFrom = -1, sTo = -1;         // or: that, from this retrace up to that one
    static inline int sOpened, sFirstGood;          // the number of the last file that was opened, and the first one that can still be read
    static inline bool sIsAnother;                  // its head has a wrong byte
    std::unique_ptr<DiscImage> file;
    int number = ++sOpened;

    static bool IsGone() { return sGone || (gRetraces >= sFrom && gRetraces < sTo); }
    long long Size() override { return file->Size(); }
    bool Read(void* to, long long offset, size_t size) override
    {
        if (IsGone() || number < sFirstGood || !file->Read(to, offset, size)) return false;
        if (sIsAnother && !offset && size > 7) ((char*)to)[7] ^= 1;
        return true;
    }
};
inline void RemovableImage__Use()
{
    RemovableImage::sOpen = gOpenFile;
    gOpenFile = [](const std::string& path) -> std::unique_ptr<DiscImage> {
        std::unique_ptr<DiscImage> file = RemovableImage::IsGone() ? 0 : RemovableImage::sOpen(path);
        if (!file) return 0;
        RemovableImage* image = new RemovableImage;
        image->file = std::move(file);
        return std::unique_ptr<DiscImage>(image);
    };
}
// "R-R", from the first retrace up to the second. false: these are not two numbers
inline bool RemovableImage__Set(const char* retraces)
{
    if (sscanf(retraces, "%d-%d", &RemovableImage::sFrom, &RemovableImage::sTo) != 2 || RemovableImage::sFrom >= RemovableImage::sTo) return false;
    RemovableImage__Use();
    return true;
}
