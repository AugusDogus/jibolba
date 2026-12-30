#pragma once
// Texture painting on private copies of the console's colour indices and palettes.
// No game or graphics calls, so a worker may do it while play continues.
#include <cstdint>
#include <string_view>
#include <vector>

namespace gx_finish {
enum class Surface {
    Plain, Portrait, Gauge, Eye, Iris, Cloth, Hair, Painted, Grass, Stone, Wood, Earth, Snow,
    Water, Leaves, Plume, Pearl, Scales, Rope, Landscape, Illustration, Cape
};
Surface Classify(std::string_view name);
enum class Format { C4, C8, RGBA8, CMPR };

struct Source {
    Surface surface;
    int width, height;
    Format format;
    bool split;
    std::vector<uint8_t> indices, palette;   // for split CMPR the second vector is the I8 alpha image
    bool operator==(const Source&) const = default;
    bool Valid() const;
    bool Enlarge() const;
    int Scale() const;
    size_t Bytes() const;
};
struct Image {
    int width, height, levels;
    std::vector<uint8_t> pixels, mask;
};
Image Paint(const Source& src);
Image ReliefMap();  // grass, stone, bark, snow in the four channels of one tile
}
