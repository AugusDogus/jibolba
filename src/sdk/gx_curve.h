#pragma once
// Bind-space tessellation. The game owns the transformations and materials.
#include <array>
#include <cstdint>
#include <vector>

struct Model;
namespace gx_curve {
// The animated vertices in view space. Both poses share the same indices.
struct Shadow {
    std::vector<std::array<float,3>> points, half;
    std::vector<uint16_t> indices;
    void Add(const Model& model, const float* matrices, const float* other, int count);
};
void Begin(unsigned frame, bool enabled);
void End();
void Clear();
}
