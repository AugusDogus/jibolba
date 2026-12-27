#include "packed_image.h"
#include <nod.h>

namespace {
int64_t ReadFile(void* file, uint64_t offset, void* to, size_t size)
{
    DiscImage* image = (DiscImage*)file;
    const long long length = image->Size();
    if (length < 0) return -1;
    if (offset >= (uint64_t)length) return 0;
    if (size > (uint64_t)length - offset) size = (size_t)((uint64_t)length - offset);
    return image->Read(to, (long long)offset, size) ? (int64_t)size : -1;
}
int64_t FileLength(void* file) { return ((DiscImage*)file)->Size(); }
void CloseFile(void* file) { delete (DiscImage*)file; }

struct PackedImage : DiscImage {
    NodHandle* disc;
    explicit PackedImage(NodHandle* d) : disc(d) {}
    ~PackedImage() override { nod_free(disc); }
    long long Size() override { return (long long)nod_disc_size(disc); }
    bool Read(void* to, long long offset, size_t size) override
    {
        if (nod_seek(disc, offset, 0) != offset) return false;
        for (size_t done = 0; done < size; ) {
            int64_t got = nod_read(disc, (uint8_t*)to + done, size - done);
            if (got <= 0) return false;
            done += (size_t)got;
        }
        return true;
    }
};
}

std::unique_ptr<DiscImage> PackedImage__Open(std::unique_ptr<DiscImage> file, std::string* problem)
{
    const NodDiscStream stream = { file.release(), ReadFile, FileLength, CloseFile };     // nod closes it, also if it does not know the file
    const NodDiscOptions options = {};
    NodHandle* disc = 0;
    if (nod_disc_open_stream(&stream, &options, &disc) == NOD_RESULT_OK) return std::unique_ptr<DiscImage>(new PackedImage(disc));
    const char* reason = nod_error_message();
    *problem = reason ? reason : "nod gives no reason";
    return 0;
}
