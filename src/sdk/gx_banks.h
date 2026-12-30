#pragma once
// The camera and the sun must see the very same rounded snow banks.
#include "gx_geometry.h"
#include "port/sdk.h"
#include <array>
#include <vector>

namespace gx_banks {
struct Bank {
    using Triangle = std::array<unsigned short,3>;
    std::vector<gx_geometry::Point> points;
    std::vector<std::array<U8,4>> colors;
    std::vector<std::array<float,2>> uv;
    struct Patch {
        std::vector<Triangle> triangles;
        std::vector<U8> commands;
    };
    std::vector<Patch> patches;
    std::vector<HostBatch> lists;
    const HostBatch* Bind() const;
};
const Bank* Get(const Model& model);
void Clear();
}
