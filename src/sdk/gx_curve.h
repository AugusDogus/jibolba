#pragma once
// Bind-space tessellation. The game owns the transformations and materials.
#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

struct HostBatch;
struct Model;
namespace gx_curve {
// The animated vertices in view space. Both poses share the same indices.
struct Shadow {
    std::vector<std::array<float,3>> points, half;
    std::vector<uint16_t> indices;
    void Add(const Model& model, const float* matrices, const float* other, int count);
};
bool HasCape(const Model& model, int count);
void Cape(const Model& model, float* matrices, int count, float time);
struct MaterialCount {
    std::string_view paint;
    unsigned batches;
};
const HostBatch* KeepState(const Model& model, std::span<const MaterialCount> replaced);
void Begin(unsigned frame, bool enabled);
void End();
void Clear();
}
