#include "disc_image.h"
#include <stdio.h>
#ifdef _WIN32
#define fseeko _fseeki64
#define ftello _ftelli64
#endif

namespace {
struct FileImage : DiscImage {
    FILE* file;
    explicit FileImage(FILE* f) : file(f) {}
    ~FileImage() override { fclose(file); }
    long long Size() override { return fseeko(file, 0, SEEK_END) ? -1 : (long long)ftello(file); }
    bool Read(void* to, long long offset, size_t size) override { return !fseeko(file, offset, SEEK_SET) && fread(to, 1, size, file) == size; }
};

std::unique_ptr<DiscImage> OpenFile(const std::string& path)
{
    FILE* file = fopen(path.c_str(), "rb");
    return std::unique_ptr<DiscImage>(file ? new FileImage(file) : 0);
}
}

std::unique_ptr<DiscImage> (*gOpenFile)(const std::string&) = OpenFile;
std::unique_ptr<DiscImage> (*gUnpackImage)(std::unique_ptr<DiscImage>, std::string*);
