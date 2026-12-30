#pragma once
// A copy of the fixed level geometry, already in the coordinate system of
// parallel sun rays. Only the drawing thread touches the graphics card.
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

struct SceneNode;

namespace gx_sun {
struct Light {
    float x, z;                       // to the light: (x, 1, z)
    float sunlight, haze;
    float r, g, b, dream;
};
using Row = std::array<float, 4>;
struct Grid {
    struct Triangle { Row start, inverse, rise; };
    struct Cell { uint32_t first, count; };
    Row origin, size;
    std::vector<Cell> cells;
    std::vector<uint32_t> links;
    std::vector<Triangle> triangles;
};
using Map = std::shared_ptr<const Grid>;
Light ForLevel(int level);
Map Collect(int level, unsigned scene, const SceneNode* tree, const Light& light);
void Clear();
}
