#pragma once
#include "gx_sun.h"
#include <aurora/gfx.hpp>

namespace gx_sun {
// All calls here belong to the drawing thread. Window is the first row of
// the view's uniform buffer: origin in ray coordinates and world units per texel.
void StartTracing(const wgpu::Device& device);
wgpu::TextureView Trace(const wgpu::Device& device, const Map& map, const Row& window);
void DrawSurfaces(const wgpu::RenderPassEncoder& pass);
void DropMap();
void StopTracing();
}
