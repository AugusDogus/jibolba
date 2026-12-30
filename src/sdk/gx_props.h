#pragma once
// The optional props use the game's model names, part numbers and joint palette.
#include "gx_scenery.h"
#include <string>

namespace gx_props {
std::string Rigid(std::string_view name, std::string_view paint, int positions);
struct Paint {
    float tint, glow;
};
Paint Lighting(std::string_view mesh, int level);
struct Part {
    unsigned bone;
    std::string_view mesh;
};
std::span<const Part> Rig(std::string_view name, std::string_view paint, int positions, int bones);
struct Attachments {
    std::span<const Part> parts;
    std::span<const gx_curve::MaterialCount> materials;
};
Attachments Enemy(std::string_view name, int positions, int bones, int batches);
gx_scenery::Matrix Mount(const gx_scenery::Mesh& mesh, const float* pose, const gx_scenery::Matrix& eye);
}
