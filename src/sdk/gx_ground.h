#pragma once

struct Model;
struct GxReplacement;
namespace gx_scenery { struct Batch; }

namespace gx_ground {
void Begin(int level);
void Clear();
void Collect(const Model& model, const float* world);
GxReplacement Lookouts(const Model& model, const float* world, gx_scenery::Batch& batch);
void Gather(gx_scenery::Batch& batch, const float* projection);
}
