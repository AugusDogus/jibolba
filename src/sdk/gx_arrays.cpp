// Vertex arrays, each copied once for a picture. The game goes back and forth between the arrays of its models, up to 1,000 times in a picture. Aurora copies the array
// of a new address each time, 15 to 37 MB for one picture; with this function in place of its own (extern/CMakeLists.txt) it is less than 2.
// An array may only change in a picture behind GXInvalidateVtxCache. The game does not even that: it gives each draw call vertices of its own.
#include <aurora/gfx.hpp>
#include <unordered_map>

namespace {
std::unordered_map<const uint8_t*, aurora::gfx::Range> sCopies;
uint32_t sPicture = UINT32_MAX;
}

namespace aurora::gfx {
// On the thread that reads the commands, one call at a time.
Range push_storage_once(const uint8_t* data, size_t length)
{
    if (uint32_t picture = current_frame(); picture != sPicture) {
        sPicture = picture;
        sCopies.clear();
    }
    Range& range = sCopies[data];
    if (range.size < length) range = push_storage(data, length);
    return range;
}
}
