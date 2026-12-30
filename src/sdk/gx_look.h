#pragma once
// Inside src/sdk/gx_*.cpp only: what gx_main.h's Look is made of.
#include "gx_main.h"
#include "../include/port/scene_fog.h"      // by its place: the folder also has headers with names of Aurora
#include <string>

namespace wgpu { class Sampler; class TextureView; }
namespace gx_scenery {
struct Batch;
const wgpu::TextureView& Relief();
const wgpu::Sampler& Brush();
}
namespace gx_look {                     // gx_look.cpp
void Start();                           // the drawing thread compiles all that the Look needs before it draws the first picture
void Remaster();                        // prepare optional passes on first use
// As Gx__SolidDrawn and Gx__SceneDrawn (port/sdk.h), for the picture that is open.
void SolidDrawn(const float* view, const float* projection, const GxSceneFog& fog, bool again,
                const gx_scenery::Batch& batch, bool halfway);
void SceneDrawn(const float* view, const float* projection, bool remaster);
void Forget();                          // before the graphics card goes
}

namespace gx_lighting {                 // gx_lighting.cpp
enum Shader { kNotLit, kChanged, kUnknown };
Shader LightByPixel(std::string& text); // changes the text of a shader of Aurora
void Load(bool by_pixel, bool highlights, bool remaster);      // for the draws that follow
int Changed();                          // shaders so far whose text was changed
int Unknown();                          // and those that light in a way that LightByPixel does not know
}
