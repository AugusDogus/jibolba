// The Look: darker corners (ambient occlusion from the depth of the picture), a glow around bright places, colours and sharpening. They are passes of our own through
// Aurora's interface for that (aurora/gfx.hpp), for each view of the scene. Taken over from the older app (runtime/src/look.cpp) and made for views that cover a
// part of the screen.
// The occlusion comes when the solid things are drawn and before water, glows and particles: these lie in front of the depth, and corners behind them take no light
// from them. For the same reason it leaves out the share of the fog. Solid things that are drawn later, among the water, get theirs in a second round.
// The rest comes when the scene is complete, before the game draws menus, texts and the jar over it.
//   1. Aurora copies the colours, and for the occlusion the depth, of the picture so far, one sample for each pixel
//   2. between its passes: occlusion and its smoothing at half the size; or the bright places, three times halved and added up again
//   3. a draw over the view darkens it, or puts the rest together
// Distance from depth: GX has z = (p4 * v + p5) / -v from -1 to 0 for a point at v, Aurora keeps -z, 1 near and 0 far. So the distance is p5 / (p4 - depth).
#include "gx_look.h"
#include "gx_scenery.h"
#include "gx_ray_map.h"
#include <aurora/gfx.hpp>
#include <dolphin/gx/GXAurora.h>
#include <math.h>
#include <string.h>
#include <algorithm>
#include <functional>
#include <unordered_map>

namespace aurora::gfx::render_worker { void enqueue_work(std::function<void()> work); }     // for Aurora's drawing thread

namespace {
using namespace aurora;

const char kShader[] = R"(
struct U {
  window: vec4f,    // origin and texel size of the current sun tile
  size: vec4f,      // of the picture in pixels, and 1 / size
  view: vec4f,      // the part of the view: left, top, right, bottom, from 0 to 1
  proj: vec4f,      // p0, p2, p4, p5 of the projection
  shift: vec2f,     // p1, p3
  radius: f32, occlusion: f32,
  bloom: f32, bright: f32, sharpening: f32, colour: f32,
  step: vec2f,      // between the samples of this pass
  mode: f32,
  again: f32,       // 1: only for what is not in the depth before
  fog: vec4f,       // start, end, near and far of GXSetFog
  fog_colour: vec4f,
  camera: mat4x4f,
  sun: vec4f,       // slope, strength and haze
  key: vec4f,       // tint and dream light
  time: f32, remaster: f32, air: u32, terrain: u32,
  colonies: array<vec4f,12>,
  actors: vec4f,    // origin in camera-relative ray coordinates, inverse extent, texel size
};
@group(0) @binding(0) var<uniform> u: U;
@group(0) @binding(1) var source: texture_2d<f32>;
@group(0) @binding(2) var depths: texture_2d<f32>;
@group(0) @binding(3) var occlusion: texture_2d<f32>;
@group(0) @binding(4) var layer: texture_2d<f32>; // bloom, reflection, or the packed surface brushes
@group(0) @binding(5) var linear: sampler;
@group(0) @binding(6) var depths_before: texture_2d<f32>;
@group(0) @binding(7) var ray_hits: texture_2d<f32>;
@group(0) @binding(8) var silhouettes: texture_2d<f32>;
struct Corner { @builtin(position) pos: vec4f, @location(0) uv: vec2f };

@vertex fn whole(@builtin(vertex_index) i: u32) -> Corner {
  let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return Corner(vec4f(p * 2.0 - 1.0, 0.0, 1.0), vec2f(p.x, 1.0 - p.y));
}

// Nothing outside the view is read: there is another player's picture.
fn inside(p: vec2i) -> vec2i { return clamp(p, vec2i(ceil(u.view.xy * u.size.xy - 0.5)), vec2i(ceil(u.view.zw * u.size.xy - 0.5)) - 1); }
fn colour_at(uv: vec2f) -> vec3f {
  let half = u.step * 0.5;
  return textureSampleLevel(source, linear, clamp(uv, u.view.xy + half, u.view.zw - half), 0.0).rgb;
}
fn depth_at(p: vec2i) -> f32 { return textureLoad(depths, inside(p), 0).r; }
fn is_done(p: vec2i, d: f32) -> bool { return u.again > 0.0 && textureLoad(depths_before, inside(p), 0).r == d; }
fn distance_of(d: f32) -> f32 { return u.proj.w / (u.proj.z - d); }
fn place_of(uv: vec2f, d: f32) -> vec3f {
  let far = distance_of(d);
  let in_view = (uv - u.view.xy) / (u.view.zw - u.view.xy);
  let n = vec2f(in_view.x * 2.0 - 1.0, 1.0 - in_view.y * 2.0);
  return vec3f((n + u.shift) * far / u.proj.xy, -far);
}

const kPoints = array<vec3f, 12>(vec3f(0.53, 0.22, 0.38), vec3f(-0.41, 0.36, 0.30), vec3f(0.12, -0.58, 0.25), vec3f(-0.27, -0.31, 0.62),
  vec3f(0.71, -0.08, 0.20), vec3f(-0.66, -0.12, 0.31), vec3f(0.05, 0.69, 0.42), vec3f(0.36, 0.47, 0.71),
  vec3f(-0.52, 0.58, 0.55), vec3f(0.48, -0.61, 0.55), vec3f(-0.15, -0.82, 0.48), vec3f(0.81, 0.40, 0.36));

// How many of 12 points around a place, on the side to which its surface looks, are behind something near.
@fragment fn occlude(in: Corner) -> @location(0) vec4f {
  let px = vec2i(in.uv * u.size.xy);
  let d = depth_at(px);
  if (d <= 0.000001 || d >= 0.999999) { return vec4f(1.0); }      // the sky, or the near plane
  if (is_done(px, d)) { return vec4f(1.0); }
  let p = place_of(in.uv, d);
  let t = u.size.zw;
  let right = place_of(in.uv + vec2f(t.x, 0.0), depth_at(px + vec2i(1, 0))) - p;
  let left = p - place_of(in.uv - vec2f(t.x, 0.0), depth_at(px - vec2i(1, 0)));
  let down = place_of(in.uv + vec2f(0.0, t.y), depth_at(px + vec2i(0, 1))) - p;
  let up = p - place_of(in.uv - vec2f(0.0, t.y), depth_at(px - vec2i(0, 1)));
  var normal = normalize(cross(select(left, right, abs(right.z) < abs(left.z)), select(up, down, abs(down.z) < abs(up.z))));
  if (dot(normal, p) > 0.0) { normal = -normal; }
  let angle = 6.2831853 * fract(52.9829189 * fract(dot(vec2f(px), vec2f(0.06711056, 0.00583715))));
  let turn = vec3f(cos(angle), sin(angle), 0.37);
  let side = normalize(turn - normal * dot(turn, normal));
  let other = cross(normal, side);
  var hidden = 0.0;
  for (var i = 0; i < 12; i++) {
    let k = kPoints[i];
    let s = p + (side * k.x + other * k.y + normal * k.z) * u.radius;
    if (-s.z <= 0.01) { continue; }
    let n = u.proj.xy * s.xy / -s.z - u.shift;
    let at = vec2f(n.x * 0.5 + 0.5, 0.5 - n.y * 0.5);
    if (any(at < vec2f(0.0)) || any(at > vec2f(1.0))) { continue; }
    let there = depth_at(vec2i(mix(u.view.xy, u.view.zw, at) * u.size.xy));
    if (there <= 0.000001) { continue; }
    let far = distance_of(there);
    hidden += select(0.0, 1.0, far < -s.z - 0.03 * u.radius) * smoothstep(0.0, 1.0, u.radius / max(abs(-p.z - far), 1e-4));
  }
  return vec4f(vec3f(1.0 - hidden / 12.0), 1.0);
}

// 5 x 5 neighbours, those at another distance count less.
@fragment fn smooth_occlusion(in: Corner) -> @location(0) vec4f {
  let far = distance_of(depth_at(vec2i(in.uv * u.size.xy)));
  var sum = 0.0;
  var weights = 0.0;
  for (var y = -2; y <= 2; y++) {
    for (var x = -2; x <= 2; x++) {
      let uv = clamp(in.uv + vec2f(f32(x), f32(y)) * u.step, u.view.xy + u.step * 0.5, u.view.zw - u.step * 0.5);
      let w = 1.0 / (1.0 + 40.0 * abs(distance_of(depth_at(vec2i(uv * u.size.xy))) - far) / max(far, 1e-3));
      sum += textureSampleLevel(occlusion, linear, uv, 0.0).r * w;
      weights += w;
    }
  }
  return vec4f(vec3f(sum / max(weights, 1e-4)), 1.0);
}

// How much of a surface at this depth is fog: what GX makes of the numbers of the game, whose far plane is not that of the projection.
fn fog_at(d: f32) -> f32 {
  let start = u.fog.x;
  let end = u.fog.y;
  let near = u.fog.z;
  let far = u.fog.w;
  if (start == end || near == far) { return 0.0; }
  let z = near * far / (far - (1.0 - d) * (far - near));
  return clamp((z - start) / (end - start), 0.0, 1.0);
}
// What the colours are multiplied with. The occlusion takes light from the surface, not from the fog in front of it. What the game draws without fog can be darker than
// the fog at its place; then it stays as it is.
@fragment fn darken(in: Corner) -> @location(0) vec4f {
  let px = vec2i(in.pos.xy);
  let d = depth_at(px);
  if (d <= 0.000001 || is_done(px, d)) { return vec4f(1.0); }
  let c = textureLoad(source, px, 0).rgb;
  let of_surface = max(c - u.fog_colour.rgb * fog_at(d), vec3f(0.0));
  let hidden = (1.0 - textureSampleLevel(occlusion, linear, in.uv, 0.0).r) * u.occlusion;
  return vec4f(1.0 - hidden * of_surface / max(c, vec3f(0.001)), 1.0);
}

fn corners(uv: vec2f, t: vec2f) -> vec3f {
  return colour_at(uv - t) + colour_at(uv + vec2f(t.x, -t.y)) + colour_at(uv + vec2f(-t.x, t.y)) + colour_at(uv + t);
}
@fragment fn bright_places(in: Corner) -> @location(0) vec4f {
  let c = corners(in.uv, u.step * 0.5) * 0.25;
  let luma = dot(c, vec3f(0.2126, 0.7152, 0.0722));
  // Let the colour of a saturated magic effect through the threshold too.
  let peak = max(c.r,max(c.g,c.b));
  let w = smoothstep(u.bright, u.bright + 0.18, mix(luma,peak,0.58*u.remaster));
  return vec4f(c * w * w, 1.0);
}
@fragment fn halve(in: Corner) -> @location(0) vec4f { return vec4f((colour_at(in.uv) * 4.0 + corners(in.uv, u.step)) / 8.0, 1.0); }
@fragment fn double(in: Corner) -> @location(0) vec4f {
  let x = vec2f(u.step.x, 0.0);
  let y = vec2f(0.0, u.step.y);
  let cross = colour_at(in.uv - x) + colour_at(in.uv + x) + colour_at(in.uv - y) + colour_at(in.uv + y);
  return vec4f((corners(in.uv, u.step) + 2.0 * cross + 4.0 * colour_at(in.uv)) / 16.0, 1.0);
}

fn coloured(c: vec3f) -> vec3f {
  var contrast = 1.06;                                    // natural
  var saturation = 1.06;
  var balance = vec3f(1.0);
  if (u.mode == 1.0) { contrast = 1.14; saturation = 1.30; }                                      // vivid
  if (u.mode == 2.0) { contrast = 1.05; saturation = 1.08; balance = vec3f(1.06, 1.0, 0.91); }      // warm
  var g = c * balance;
  g = clamp(mix(vec3f(dot(g, vec3f(0.2126, 0.7152, 0.0722))), g, saturation), vec3f(0.0), vec3f(1.0));
  return clamp(g + 2.0 * (contrast - 1.0) * g * (1.0 - g) * (2.0 * g - 1.0), vec3f(0.0), vec3f(1.0));     // black and white stay
}

// A gentle S curve through the midtones with a cooler toe. Scale by
// luminance to keep the colour of skin and bright petals through the rolloff.
fn grade(c: vec3f) -> vec3f {
  let y = dot(c,vec3f(0.25,0.64,0.11));
  let toe = (1.0-smoothstep(0.08,0.48,y))*smoothstep(0.0,0.17,y);
  let room = 4.0*y*(1.0-y);
  let light = smoothstep(0.14,0.91,y);
  let ink = vec3f(0.002,0.009,0.026)*toe;
  let paper = vec3f(0.046,0.028,0.002)*room*light;
  let gain = 1.0 + 0.074*toe + 0.061*room*(light*2.0-0.6);
  let value = c * gain + (1.0-c)*(ink+paper);
  return mix(value,c,smoothstep(vec3f(0.82),vec3f(1.04),value));
}
@fragment fn together(in: Corner) -> @location(0) vec4f {
  let px = vec2i(in.pos.xy);
  let old = textureLoad(source, px, 0);
  var c = old.rgb;
  if (u.sharpening > 0.0) {
    let n = textureLoad(source, inside(px - vec2i(0, 1)), 0).rgb;
    let s = textureLoad(source, inside(px + vec2i(0, 1)), 0).rgb;
    let e = textureLoad(source, inside(px + vec2i(1, 0)), 0).rgb;
    let w = textureLoad(source, inside(px - vec2i(1, 0)), 0).rgb;
    let lo = min(min(n, s), min(e, w));
    let hi = max(max(n, s), max(e, w));
    let strength = 1.2 + u.remaster*(1.05 - 1.66*smoothstep(0.14,0.44,length(hi-lo)));
    c = clamp(c + (c - (n + s + e + w) * 0.25) * u.sharpening * strength, lo * 0.9, hi * 1.1 + 0.02);
  }
  // The levels of the glow add up to four times the light of a large bright place, like snow. So it only takes a share of what is left up to white: differences
  // in what is bright already stay.
  let g = textureSampleLevel(layer, linear, in.uv, 0.0).rgb * u.bloom;
  c = c + (vec3f(1.0) - c) * g / (vec3f(1.0) + g);
  c = mix(c, coloured(c), u.colour);
  if (u.remaster > 0.0) { c = mix(c,grade(saturate(c)),u.colour); }
  return vec4f(clamp(c, vec3f(0.0), vec3f(1.0)), old.a);
}
)"
#include "gx_daylight.inc"
#include "gx_dream.inc"
#include "gx_ripples.inc"
#include "gx_air.inc"
#include "gx_relief.inc"
;

struct Uniforms {
    gx_sun::Row window;
    float size[4], view[4], proj[4], shift[2], radius, occlusion, bloom, bright, sharpening, colour, step[2], mode, again, fog[4], fog_colour[4];
    gx_scenery::Matrix camera;
    gx_sun::Light light;
    float time, remaster;
    gx_scenery::Air::Kind air;
    uint32_t terrain;
    gx_scenery::Air::Colonies colonies;
    gx_sun::Row actors;
};
constexpr unsigned kShadowSide = 1024;
constexpr auto kShadowFormat = wgpu::TextureFormat::R16Float;

const int kLevels = 4;                  // of the glow; the first has half the size of the picture
enum Pass { kOcclude, kSmooth, kLight, kBlurLight, kDarken, kBright, kHalve, kDouble = kHalve + kLevels - 1, kTogether = kDouble + kLevels - 1, kPasses };

// One round for one view of one picture. Aurora's drawing thread uses it up to two pictures after the game's thread has filled it in.
struct View {
    bool darkens;                       // with the occlusion; otherwise all the rest
    wgpu::TextureView colour, depth, depth_before;
    uint32_t width, height, left, top, right, bottom;
    bool glows;
    bool remaster, terrain;
    gx_sun::Map map;
    gx_sun::Row window;
    gfx::Range waterPoints, waterIndices;
    uint32_t waterCount, reflectionCount, particles;
    gfx::Range emitters;
    uint32_t lightCount;
    gfx::Range castPoints, castIndices;
    uint32_t castCount;
    gfx::Range uniforms[kPasses];
};
View sViews[64];                        // three rounds for each of two views, also in the pictures in between
uint32_t sNext;
wgpu::TextureView sSolidDepth;          // of the first round for the present view
gx_sun::Row sSilhouette;
gfx::EncoderTaskId sTask;
gfx::DrawTypeId sDraw;

// All below belongs to the drawing thread.
struct Made {
    wgpu::ShaderModule shader;
    wgpu::BindGroupLayout layout;
    wgpu::PipelineLayout pipeline_layout;
    wgpu::Sampler sampler;
    wgpu::RenderPipeline passes[kPasses];                           // kHalve and kDouble only at their first place
    wgpu::RenderPipeline traceWater, projectActors, slopes;
    std::unordered_map<uint64_t, wgpu::RenderPipeline> darken, light, relief, water, lamps, air, together;
    wgpu::TextureView white, black;
    uint32_t width = 0, height = 0;
    bool remaster;
    wgpu::TextureView occlusion, smoothed, glow[kLevels], hits, actors;
} sMade;

wgpu::TextureView NewTexture(const wgpu::Device& device, uint32_t width, uint32_t height, wgpu::TextureFormat format)
{
    wgpu::TextureDescriptor d;
    d.label = "Look";
    d.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
    d.size = { std::max(1u, width), std::max(1u, height), 1 };
    d.format = format;
    return device.CreateTexture(&d).CreateView();
}

wgpu::TextureView OneColour(const wgpu::Device& device, const wgpu::Queue& queue, uint8_t value)
{
    wgpu::TextureDescriptor d;
    d.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
    d.size = { 1, 1, 1 };
    d.format = wgpu::TextureFormat::RGBA8Unorm;
    wgpu::Texture texture = device.CreateTexture(&d);
    const uint8_t pixel[4] = { value, value, value, 255 };
    wgpu::TexelCopyTextureInfo to;
    to.texture = texture;
    wgpu::TexelCopyBufferLayout from;
    from.bytesPerRow = 4;
    from.rowsPerImage = 1;
    queue.WriteTexture(&to, pixel, sizeof pixel, &from, &d.size);
    return texture.CreateView();
}

wgpu::RenderPipeline NewPipeline(const wgpu::Device& device, const char* function, wgpu::TextureFormat format, bool add)
{
    wgpu::BlendState blend;
    blend.color = { wgpu::BlendOperation::Add, wgpu::BlendFactor::One, wgpu::BlendFactor::One };
    wgpu::ColorTargetState target;
    target.format = format;
    target.blend = add ? &blend : nullptr;
    wgpu::FragmentState fragment;
    fragment.module = sMade.shader;
    fragment.entryPoint = function;
    fragment.targetCount = 1;
    fragment.targets = &target;
    wgpu::RenderPipelineDescriptor d;
    d.label = function;
    d.layout = sMade.pipeline_layout;
    d.vertex.module = sMade.shader;
    d.vertex.entryPoint = "whole";
    d.fragment = &fragment;
    return device.CreateRenderPipeline(&d);
}

void Make(const wgpu::Device& device, const wgpu::Queue& queue)
{
    WGPUShaderSourceWGSL source = WGPU_SHADER_SOURCE_WGSL_INIT;
    source.code = { kShader, sizeof kShader - 1 };
    WGPUShaderModuleDescriptor module = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
    module.nextInChain = &source.chain;
    sMade.shader = wgpu::ShaderModule::Acquire(wgpuDeviceCreateShaderModule(device.Get(), &module));      // not by the C++ name, which Aurora's files have for gx_lighting.cpp
    wgpu::BindGroupLayoutEntry entries[9] = {};
    for (uint32_t i = 0; i < std::size(entries); i++) {
        entries[i].binding = i;
        entries[i].visibility = wgpu::ShaderStage::Fragment;
        if (i > 0 && i != 5) entries[i].texture.sampleType = i == 2 || i >= 6 ? wgpu::TextureSampleType::UnfilterableFloat : wgpu::TextureSampleType::Float;
    }
    entries[0].buffer.type = wgpu::BufferBindingType::Uniform;
    entries[0].visibility |= wgpu::ShaderStage::Vertex;
    entries[5].sampler.type = wgpu::SamplerBindingType::Filtering;
    wgpu::BindGroupLayoutDescriptor layout;
    layout.entryCount = std::size(entries);
    layout.entries = entries;
    sMade.layout = device.CreateBindGroupLayout(&layout);
    wgpu::PipelineLayoutDescriptor pipeline;
    pipeline.bindGroupLayoutCount = 1;
    pipeline.bindGroupLayouts = &sMade.layout;
    sMade.pipeline_layout = device.CreatePipelineLayout(&pipeline);
    wgpu::SamplerDescriptor sampler;
    sampler.magFilter = sampler.minFilter = wgpu::FilterMode::Linear;
    sMade.sampler = device.CreateSampler(&sampler);
    const wgpu::TextureFormat plain = wgpu::TextureFormat::RGBA8Unorm, wide = wgpu::TextureFormat::RGBA16Float;
    sMade.passes[kOcclude] = NewPipeline(device, "occlude", plain, false);
    sMade.passes[kSmooth] = NewPipeline(device, "smooth_occlusion", plain, false);
    sMade.passes[kBright] = NewPipeline(device, "bright_places", wide, false);
    sMade.passes[kHalve] = NewPipeline(device, "halve", wide, false);
    sMade.passes[kDouble] = NewPipeline(device, "double", wide, true);
    sMade.white = OneColour(device, queue, 255);
    sMade.black = OneColour(device, queue, 0);
}

// The pipeline of the draw into the picture, for one kind of picture.
enum class Layer { Occlusion, Light, Slopes, Relief, Shadow, TraceWater, Water, Lamps, Air, Together };
wgpu::RenderPipeline NewDraw(const wgpu::Device& device, const gfx::RenderTargetLayout& layout, Layer layer)
{
    // Darkened by a factor, so that each sample of an edge keeps its own colour for what is drawn over it.
    wgpu::BlendState multiply;
    multiply.color = { wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::Src };
    if (layer == Layer::Light || layer == Layer::Relief) multiply.color = { wgpu::BlendOperation::Add, wgpu::BlendFactor::One, wgpu::BlendFactor::SrcAlpha };
    if (layer == Layer::Water) multiply.color = { wgpu::BlendOperation::Add, wgpu::BlendFactor::SrcAlpha, wgpu::BlendFactor::OneMinusSrcAlpha };
    if (layer == Layer::Air) multiply.color = { wgpu::BlendOperation::Add, wgpu::BlendFactor::One, wgpu::BlendFactor::OneMinusSrcAlpha };
    if (layer == Layer::Lamps) multiply.color = { wgpu::BlendOperation::Add, wgpu::BlendFactor::One, wgpu::BlendFactor::OneMinusSrc };
    if (layer == Layer::Shadow) multiply.color = { wgpu::BlendOperation::Max, wgpu::BlendFactor::One, wgpu::BlendFactor::One };
    multiply.alpha = { wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One };
    wgpu::ColorTargetState targets[gfx::MaxColorAttachments];
    for (uint32_t i = 0; i < layout.colorAttachmentCount; i++) {
        targets[i].format = layout.colorAttachments[i].format;
        targets[i].writeMask = i == gfx::SceneColorAttachmentIndex ? wgpu::ColorWriteMask::All : wgpu::ColorWriteMask::None;
        if (layer != Layer::Together && layer != Layer::TraceWater && layer != Layer::Slopes && i == gfx::SceneColorAttachmentIndex) targets[i].blend = &multiply;
    }
    wgpu::FragmentState fragment;
    fragment.module = sMade.shader;
    switch (layer) {
        case Layer::Occlusion: fragment.entryPoint = "darken"; break;
        case Layer::Light: fragment.entryPoint = "apply_light"; break;
        case Layer::Slopes: fragment.entryPoint = "slopes"; break;
        case Layer::Relief: fragment.entryPoint = "relief"; break;
        case Layer::Shadow: fragment.entryPoint = "height"; break;
        case Layer::TraceWater: fragment.entryPoint = "trace_water"; break;
        case Layer::Water: fragment.entryPoint = "reflect_water"; break;
        case Layer::Lamps: fragment.entryPoint = "radiate"; break;
        case Layer::Air: fragment.entryPoint = "glint"; break;
        case Layer::Together: fragment.entryPoint = "together"; break;
    }
    fragment.targetCount = layout.colorAttachmentCount;
    fragment.targets = targets;
    wgpu::DepthStencilState depth;
    depth.format = layout.depthStencilFormat;
    depth.depthWriteEnabled = wgpu::OptionalBool::False;
    depth.depthCompare = wgpu::CompareFunction::Always;
    wgpu::RenderPipelineDescriptor d;
    d.label = "Look";
    d.layout = sMade.pipeline_layout;
    d.vertex.module = sMade.shader;
    d.vertex.entryPoint = "whole";
    if (layer == Layer::Air) {
        d.vertex.entryPoint = "drift";
        depth.depthCompare = wgpu::CompareFunction::GreaterEqual;
    }
    wgpu::VertexAttribute point;
    wgpu::VertexBufferLayout buffer;
    wgpu::VertexAttribute rows[3];
    if (layer == Layer::Lamps || layer == Layer::Relief || layer == Layer::Slopes) {
        static_assert(sizeof(gx_scenery::Light) == 32);
        static_assert(sizeof(gx_sun::Grid::Triangle) == 48);
        buffer.attributeCount = layer == Layer::Lamps ? 2 : 3;
        for (uint32_t i = 0; i < buffer.attributeCount; ++i) {
            rows[i].format = wgpu::VertexFormat::Float32x4;
            rows[i].offset = 16*i;
            rows[i].shaderLocation = i;
        }
        buffer.arrayStride = 16*buffer.attributeCount;
        buffer.stepMode = wgpu::VertexStepMode::Instance;
        buffer.attributes = rows;
        d.vertex.buffers = &buffer;
        d.vertex.bufferCount = 1;
        d.vertex.entryPoint = layer == Layer::Lamps ? "lamp" : "earth";
        if (layer == Layer::Relief) depth.depthCompare = wgpu::CompareFunction::GreaterEqual;
    }
    if (layer == Layer::Shadow) {
        point.format = wgpu::VertexFormat::Float32x3;
        buffer.arrayStride = sizeof(float)*3;
        buffer.attributes = &point;
        buffer.attributeCount = 1;
        d.vertex.buffers = &buffer;
        d.vertex.bufferCount = 1;
        d.vertex.entryPoint = "pose_vertex";
    }
    if (layer == Layer::Water || layer == Layer::TraceWater) {
        static_assert(sizeof(gx_scenery::Water::Vertex) == 16);
        rows[0].format = wgpu::VertexFormat::Float32x3;
        rows[1].format = wgpu::VertexFormat::Unorm8x4;
        rows[1].offset = 12;
        rows[1].shaderLocation = 1;
        buffer.arrayStride = sizeof(gx_scenery::Water::Vertex);
        buffer.attributes = rows;
        buffer.attributeCount = 2;
        d.vertex.buffers = &buffer;
        d.vertex.bufferCount = 1;
        d.vertex.entryPoint = "water_vertex";
        d.primitive.topology = wgpu::PrimitiveTopology::TriangleStrip;
        d.primitive.stripIndexFormat = wgpu::IndexFormat::Uint16;
        depth.depthCompare = wgpu::CompareFunction::GreaterEqual;
    }
    d.depthStencil = depth.format == wgpu::TextureFormat::Undefined ? nullptr : &depth;
    d.multisample.count = layout.sampleCount;
    d.fragment = &fragment;
    return device.CreateRenderPipeline(&d);
}

enum class Inputs { Scene, Shadow, Relief };
wgpu::BindGroup Bind(const wgpu::Device& device, const wgpu::Buffer& uniforms, gfx::Range range, const wgpu::TextureView& source, const wgpu::TextureView& depth,
    const wgpu::TextureView& depth_before, const wgpu::TextureView& occlusion, const wgpu::TextureView& layer, Inputs inputs = Inputs::Scene)
{
    wgpu::BindGroupEntry entries[9] = {};
    for (uint32_t i = 0; i < std::size(entries); i++) entries[i].binding = i;
    entries[0].buffer = uniforms;
    entries[0].offset = range.offset;
    entries[0].size = sizeof(Uniforms);
    entries[1].textureView = source;
    entries[2].textureView = depth;
    entries[3].textureView = occlusion;
    entries[4].textureView = layer;
    entries[5].sampler = inputs == Inputs::Relief ? gx_scenery::Brush() : sMade.sampler;
    entries[6].textureView = depth_before;
    entries[7].textureView = sMade.hits ? sMade.hits : sMade.black;
    entries[8].textureView = inputs != Inputs::Shadow && sMade.actors ? sMade.actors : sMade.black;
    wgpu::BindGroupDescriptor d;
    d.layout = sMade.layout;
    d.entryCount = std::size(entries);
    d.entries = entries;
    return device.CreateBindGroup(&d);
}

// A texture that is not read may be any that fits; the colours fit where no depth was copied.
const wgpu::TextureView& DepthOf(const View& v) { return v.depth ? v.depth : v.colour; }
const wgpu::TextureView& DepthBefore(const View& v) { return v.depth_before ? v.depth_before : v.colour; }

void Water(const wgpu::RenderPassEncoder& pass, const View& v, const wgpu::Buffer& vertices, const wgpu::Buffer& indices,
           const wgpu::RenderPipeline& pipeline, uint32_t count, float sx, float sy)
{
    pass.SetViewport(v.left*sx, v.top*sy, (v.right-v.left)*sx, (v.bottom-v.top)*sy, 0, 1);
    pass.SetPipeline(pipeline);
    pass.SetVertexBuffer(0, vertices, v.waterPoints.offset, v.waterPoints.size);
    pass.SetIndexBuffer(indices, wgpu::IndexFormat::Uint16, v.waterIndices.offset, v.waterIndices.size);
    pass.DrawIndexed(count);
}

// Dynamic silhouettes share the direction of the static ray map but have
// shorter range and finer texels. Maximum height is the first hit from above.
void ProjectActors(const gfx::EncoderTaskContext& c, const wgpu::CommandEncoder& commands, const View& v)
{
    if (!sMade.actors) sMade.actors = NewTexture(c.device, kShadowSide, kShadowSide, kShadowFormat);
    wgpu::RenderPassColorAttachment target;
    target.view = sMade.actors;
    target.loadOp = wgpu::LoadOp::Clear;
    target.clearValue.r = -65504;
    target.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor d;
    d.label = "Character silhouettes";
    d.colorAttachmentCount = 1;
    d.colorAttachments = &target;
    auto pass = commands.BeginRenderPass(&d);
    pass.SetPipeline(sMade.projectActors);
    pass.SetBindGroup(0, Bind(c.device, c.uniformBuffer, v.uniforms[kOcclude], sMade.black, sMade.black, sMade.black, sMade.black, sMade.black, Inputs::Shadow));
    pass.SetVertexBuffer(0, c.vertexBuffer, v.castPoints.offset, v.castPoints.size);
    pass.SetIndexBuffer(c.indexBuffer, wgpu::IndexFormat::Uint16, v.castIndices.offset, v.castIndices.size);
    pass.DrawIndexed(v.castCount);
    pass.End();
}

// Between two passes of Aurora: everything but the draw into the picture.
void Prepare(const gfx::EncoderTaskContext& c, const wgpu::CommandEncoder& commands, const void* payload, size_t, void*)
{
    View& v = sViews[*(const uint32_t*)payload];
    if (v.darkens && !v.map && sMade.hits) {
        sMade.hits = nullptr;
        gx_sun::DropMap();
    }
    if (sMade.width != v.width || sMade.height != v.height || (v.darkens && sMade.remaster != v.remaster)) {
        sMade.width = v.width;
        sMade.height = v.height;
        sMade.remaster = v.remaster;
        const auto format = v.remaster ? wgpu::TextureFormat::RGBA16Float : wgpu::TextureFormat::RGBA8Unorm;
        sMade.occlusion = NewTexture(c.device, v.width / 2, v.height / 2, format);
        sMade.smoothed = NewTexture(c.device, v.width / 2, v.height / 2, format);
        for (int i = 0; i < kLevels; i++) sMade.glow[i] = NewTexture(c.device, v.width >> (i + 1), v.height >> (i + 1), wgpu::TextureFormat::RGBA16Float);
    }
    auto pass = [&](int pipeline, int uniforms, const wgpu::TextureView& to, const wgpu::TextureView& source, const wgpu::TextureView& occlusion) {
        wgpu::RenderPassColorAttachment target;
        target.view = to;
        target.loadOp = pipeline == kDouble ? wgpu::LoadOp::Load : wgpu::LoadOp::Clear;
        target.storeOp = wgpu::StoreOp::Store;
        wgpu::RenderPassDescriptor d;
        d.label = "Look";
        d.colorAttachmentCount = 1;
        d.colorAttachments = &target;
        wgpu::RenderPassEncoder p = commands.BeginRenderPass(&d);
        p.SetPipeline(sMade.passes[pipeline]);
        p.SetBindGroup(0, Bind(c.device, c.uniformBuffer, v.uniforms[uniforms], source, DepthOf(v), DepthBefore(v), occlusion, sMade.black));
        p.Draw(3);
        p.End();
    };
    if (v.darkens) {
        if (v.remaster) {
            if (v.castCount) ProjectActors(c, commands, v);
            if (v.map) sMade.hits = gx_sun::Trace(c.device, v.map, v.window);
            v.map.reset();
            if (v.terrain) {
                // The blur destination is free until after the light pass.
                wgpu::RenderPassColorAttachment target;
                target.view = sMade.smoothed;
                target.loadOp = wgpu::LoadOp::Clear;
                target.storeOp = wgpu::StoreOp::Store;
                wgpu::RenderPassDescriptor d;
                d.label = "Landscape normals";
                d.colorAttachmentCount = 1;
                d.colorAttachments = &target;
                auto p = commands.BeginRenderPass(&d);
                const float sx = std::max(1u,v.width/2)/float(v.width), sy = std::max(1u,v.height/2)/float(v.height);
                p.SetViewport(v.left*sx, v.top*sy, (v.right-v.left)*sx, (v.bottom-v.top)*sy, 0, 1);
                p.SetPipeline(sMade.slopes);
                p.SetBindGroup(0, Bind(c.device, c.uniformBuffer, v.uniforms[kOcclude], sMade.black, v.depth, sMade.black, sMade.black, sMade.black));
                gx_sun::DrawSurfaces(p);
                p.End();
            }
            pass(kLight, kOcclude, sMade.occlusion, v.colour, v.terrain ? sMade.smoothed : sMade.white);
            pass(kBlurLight, kSmooth, sMade.smoothed, sMade.black, sMade.occlusion);
            if (v.waterCount) {
                // Reuse the first light texture. Its filtered result is in smoothed.
                wgpu::RenderPassColorAttachment target;
                target.view = sMade.occlusion;
                target.loadOp = wgpu::LoadOp::Clear;
                target.storeOp = wgpu::StoreOp::Store;
                wgpu::RenderPassDescriptor d;
                d.label = "Water reflections";
                d.colorAttachmentCount = 1;
                d.colorAttachments = &target;
                auto p = commands.BeginRenderPass(&d);
                p.SetBindGroup(0, Bind(c.device, c.uniformBuffer, v.uniforms[kDarken], v.colour, v.depth, DepthBefore(v), sMade.white, sMade.black));
                Water(p, v, c.vertexBuffer, c.indexBuffer, sMade.traceWater, v.reflectionCount, std::max(1u,v.width/2)/float(v.width), std::max(1u,v.height/2)/float(v.height));
                p.End();
            }
        } else {
            pass(kOcclude, kOcclude, sMade.occlusion, sMade.black, sMade.white);
            pass(kSmooth, kSmooth, sMade.smoothed, sMade.black, sMade.occlusion);
        }
        return;
    }
    if (!v.glows) return;
    pass(kBright, kBright, sMade.glow[0], v.colour, sMade.white);
    for (int i = 1; i < kLevels; i++) pass(kHalve, kHalve + i - 1, sMade.glow[i], sMade.glow[i - 1], sMade.white);
    for (int i = kLevels - 1; i > 0; i--) pass(kDouble, kDouble + i - 1, sMade.glow[i - 1], sMade.glow[i], sMade.white);
}

// The draw into the picture.
void Draw(const gfx::DrawContext& c, const wgpu::RenderPassEncoder& pass, const void* payload, size_t, void*)
{
    const View& v = sViews[*(const uint32_t*)payload];
    wgpu::RenderPipeline& pipeline = (!v.darkens ? sMade.together : v.remaster ? sMade.light : sMade.darken)[c.layout.key];
    if (!pipeline) pipeline = NewDraw(c.device, c.layout, !v.darkens ? Layer::Together : v.remaster ? Layer::Light : Layer::Occlusion);
    pass.SetViewport(0, 0, v.width, v.height, 0, 1);
    pass.SetScissorRect(v.left, v.top, v.right - v.left, v.bottom - v.top);
    pass.SetPipeline(pipeline);
    const auto main = Bind(c.device, c.uniformBuffer, v.uniforms[v.darkens ? kDarken : kTogether], v.colour, DepthOf(v), DepthBefore(v), v.darkens ? sMade.smoothed : sMade.white,
        v.glows ? sMade.glow[0] : v.waterCount ? sMade.occlusion : sMade.black);
    pass.SetBindGroup(0, main);
    pass.Draw(3);
    if (v.terrain) {
        auto& terrain = sMade.relief[c.layout.key];
        if (!terrain) terrain = NewDraw(c.device, c.layout, Layer::Relief);
        pass.SetViewport(v.left, v.top, v.right-v.left, v.bottom-v.top, 0, 1);
        pass.SetPipeline(terrain);
        pass.SetBindGroup(0, Bind(c.device, c.uniformBuffer, v.uniforms[kDarken], v.colour, v.depth, DepthBefore(v), sMade.smoothed, gx_scenery::Relief(), Inputs::Relief));
        gx_sun::DrawSurfaces(pass);
        pass.SetBindGroup(0, main);
    }
    if (v.waterCount) {
        auto& water = sMade.water[c.layout.key];
        if (!water) water = NewDraw(c.device, c.layout, Layer::Water);
        Water(pass, v, c.vertexBuffer, c.indexBuffer, water, v.waterCount, 1, 1);
    }
    if (v.lightCount || v.particles) pass.SetViewport(v.left, v.top, v.right-v.left, v.bottom-v.top, 0, 1);
    if (v.lightCount) {
        auto& lamps = sMade.lamps[c.layout.key];
        if (!lamps) lamps = NewDraw(c.device, c.layout, Layer::Lamps);
        pass.SetPipeline(lamps);
        pass.SetVertexBuffer(0, c.vertexBuffer, v.emitters.offset, v.emitters.size);
        pass.Draw(6, v.lightCount);
    }
    if (v.particles) {
        auto& air = sMade.air[c.layout.key];
        if (!air) air = NewDraw(c.device, c.layout, Layer::Air);
        pass.SetPipeline(air);
        pass.Draw(6, v.particles);
    }
}
}

// Compiling takes 0.14 s, and in the first scene the sound would break off for that long. At each start, not only the first: when Aurora has compiled its list, it takes
// everything out of the cache folder that the program has not used until then.
void gx_look::Start()
{
    gfx::render_worker::enqueue_work([layout = gfx::scene_render_target_layout()] {
        Make(gfx::device(), gfx::queue());
        sMade.darken[layout.key] = NewDraw(gfx::device(), layout, Layer::Occlusion);
        sMade.together[layout.key] = NewDraw(gfx::device(), layout, Layer::Together);
    });
}

void gx_look::Remaster()
{
    gx_scenery::Start();
    gfx::render_worker::enqueue_work([layout = gfx::scene_render_target_layout()] {
        if (sMade.traceWater) return;
        const auto device = gfx::device();
        constexpr auto wide = wgpu::TextureFormat::RGBA16Float;
        sMade.passes[kLight] = NewPipeline(device, "illuminate", wide, false);
        sMade.passes[kBlurLight] = NewPipeline(device, "smooth_light", wide, false);
        gfx::RenderTargetLayout half;
        half.colorAttachmentCount = 1;
        half.colorAttachments[0].format = wide;
        sMade.traceWater = NewDraw(device, half, Layer::TraceWater);
        sMade.slopes = NewDraw(device, half, Layer::Slopes);
        half.colorAttachments[0].format = kShadowFormat;
        sMade.projectActors = NewDraw(device, half, Layer::Shadow);
        sMade.light[layout.key] = NewDraw(device, layout, Layer::Light);
        sMade.relief[layout.key] = NewDraw(device, layout, Layer::Relief);
        sMade.water[layout.key] = NewDraw(device, layout, Layer::Water);
        sMade.lamps[layout.key] = NewDraw(device, layout, Layer::Lamps);
        sMade.air[layout.key] = NewDraw(device, layout, Layer::Air);
        gx_sun::StartTracing(device);
    });
}

void gx_look::Forget()
{
    if (sTask) gfx::unregister_encoder_task_type(sTask);
    if (sDraw) gfx::unregister_draw_type(sDraw);
    sTask = sDraw = 0;
    for (View& v : sViews) v = View();
    sSolidDepth = nullptr;
    gx_sun::StopTracing();
    sMade = Made();
}

namespace {
// Takes the picture so far for one round. nullptr: there is nothing to do, or nothing to do it with.
View* Begin(const float* view, bool darkens)
{
    if (!sTask) {
        gfx::EncoderTaskDescriptor task;
        task.label = "Look";
        task.callback = Prepare;
        sTask = gfx::register_encoder_task_type(task);
        gfx::DrawTypeDescriptor draw;
        draw.label = "Look";
        draw.draw = Draw;
        sDraw = gfx::register_draw_type(draw);
    }
    gfx::ResolvedTargets now;       // waits until all commands so far are read
    gfx::ResolveDesc wanted;
    wanted.depth = darkens;
    if (!gfx::resolve_pass(wanted, now) || !now.color || (darkens && !now.depth)) return nullptr;
    View& v = sViews[sNext];
    v = View();
    v.darkens = darkens;
    v.colour = now.color;
    v.depth = now.depth;
    v.width = now.width;
    v.height = now.height;
    v.left = std::min(uint32_t(lroundf(view[0] * now.width)), now.width);
    v.top = std::min(uint32_t(lroundf(view[1] * now.height)), now.height);
    v.right = std::min(uint32_t(lroundf((view[0] + view[2]) * now.width)), now.width);
    v.bottom = std::min(uint32_t(lroundf((view[1] + view[3]) * now.height)), now.height);
    return v.left < v.right && v.top < v.bottom ? &v : nullptr;
}

Uniforms NewUniforms(const View& v, const float* p)
{
    const float w = v.width, h = v.height;
    return { {}, { w, h, 1 / w, 1 / h }, { v.left / w, v.top / h, v.right / w, v.bottom / h }, { p[0], p[2], p[4], p[5] }, { p[1], p[3] } };
}
void Push(View& v, Uniforms& u, int pass, float pixels)         // pixels of the picture between two samples
{
    u.step[0] = pixels / v.width;
    u.step[1] = pixels / v.height;
    v.uniforms[pass] = gfx::push_uniform((const uint8_t*)&u, sizeof u);
}
void End()
{
    const uint32_t number = sNext;
    sNext = (sNext + 1) % (sizeof sViews / sizeof *sViews);
    if (gfx::push_encoder_task(sTask, &number, sizeof number)) gfx::push_custom_draw(sDraw, &number, sizeof number);
}
}

void gx_look::SolidDrawn(const float* view, const float* p, const GxSceneFog& fog, bool again,
                         const gx_scenery::Batch& batch, bool halfway)
{
    const auto& world = batch.world;
    const gx_main::Look& look = gx_main::CurrentLook();
    if (!again) {
        sSolidDepth = nullptr;
        sSilhouette = {};
    }
    const bool light = look.remaster && world.level >= 0;
    if ((!light && look.occlusion <= 0) || !gfx::uses_reversed_z() || (again && !sSolidDepth)) return;
    View* v = Begin(view, true);
    if (!v) return;
    v->depth_before = sSolidDepth;
    sSolidDepth = again ? nullptr : v->depth;
    Uniforms u = NewUniforms(*v, p);
    v->remaster = light;
    if (light) {
        const auto& water = batch.water;
        if (!water.strips.empty()) {
            v->waterPoints = gfx::push_verts((const uint8_t*)water.vertices.data(), water.vertices.size()*sizeof(water.vertices[0]), 4);
            v->waterIndices = gfx::push_indices((const uint8_t*)water.strips.data(), water.strips.size()*sizeof(uint16_t), 4);
            if (v->waterPoints.size && v->waterIndices.size) {
                v->waterCount = uint32_t(water.strips.size());
                v->reflectionCount = water.reflectionCount;
            }
        }
        u.camera = halfway ? world.halfCamera : world.camera;
        u.light = world.light;
        const auto& shadow = batch.shadow;
        if (!shadow.indices.empty() && !again) {
            const auto& points = halfway && !shadow.half.empty() ? shadow.half : shadow.points;
            v->castPoints = gfx::push_verts((const uint8_t*)points.data(), points.size()*sizeof(points[0]), 4);
            v->castIndices = gfx::push_indices((const uint8_t*)shadow.indices.data(), shadow.indices.size()*sizeof(uint16_t), 4);
            if (v->castPoints.size && v->castIndices.size) {
                v->castCount = uint32_t(shadow.indices.size());
                // Snap the texels to the world. Store small heights relative to
                // the camera so a half float can still resolve the toes.
                const auto& m = u.camera;
                constexpr float extent = 32, texel = extent/kShadowSide;
                auto anchor = [&](int axis, float slope) {
                    auto eye = [&](int i) { return -m[i]*m[12] - m[i+1]*m[13] - m[i+2]*m[14]; };
                    const float q = eye(axis) - slope*eye(4);
                    const float center = q - 6*(m[axis+2]-slope*m[6]);
                    return floorf(center/texel) * texel - extent/2 - q;
                };
                sSilhouette = {anchor(0,u.light.x),anchor(8,u.light.z),1/extent,texel};
            }
        }
        u.actors = sSilhouette;
        u.time = world.time - (halfway ? 1.f/60 : 0);
        u.remaster = 1;
        u.bloom = look.bloom;
        gx_scenery::Light lights[96];
        if (const auto count = batch.Lights(halfway,lights)) {
            v->emitters = gfx::push_verts((const uint8_t*)lights, count*sizeof(lights[0]), 4);
            if (v->emitters.size) v->lightCount = count;
        }
        u.air = world.air.kind;
        u.colonies = world.air.colonies;
        if (!again) v->particles = world.air.count;
        else if (world.air.kind == gx_scenery::Air::Fireflies) {
            // The rosettes are drawn late. Only their occupied groups
            // belong here. The free fireflies already drew with the sky.
            for (const auto& host : u.colonies) if (host[3]) v->particles += 3;
        }
        v->map = world.map;
        v->terrain = !again && v->map;
        u.terrain = v->terrain;
        if (v->map) {
            // A 96 metre square in light space. Snap to the same texel grid
            // as the camera moves, with overlap for soft shadows at its edge.
            const auto& c = u.camera;
            auto eye = [&](int i) { return -c[i]*c[12] - c[i+1]*c[13] - c[i+2]*c[14]; };
            auto origin = [](float x) { return 24 * floorf(x/24 + 0.5f) - 48; };
            u.window = {origin(eye(0) - eye(4)*u.light.x), origin(eye(8) - eye(4)*u.light.z), 1.f/16, 1};
            v->window = u.window;
        }
    }
    u.radius = 0.55f;               // in the units of the levels
    u.occlusion = look.occlusion * 0.85f;
    u.again = again;
    const float numbers[4] = { fog.start, fog.end, fog.nearZ, fog.farZ };
    memcpy(u.fog, numbers, sizeof numbers);
    memcpy(u.fog_colour, fog.color, sizeof fog.color);
    Push(*v, u, kOcclude, 1);
    Push(*v, u, kSmooth, 2);
    Push(*v, u, kDarken, 1);
    End();
}

void gx_look::SceneDrawn(const float* view, const float* p, bool remaster)
{
    const gx_main::Look& look = gx_main::CurrentLook();
    if (look.bloom <= 0 && look.sharpening <= 0 && look.colour_strength <= 0) return;
    View* v = Begin(view, false);
    if (!v) return;
    v->glows = look.bloom > 0;
    Uniforms u = NewUniforms(*v, p);
    u.remaster = remaster;
    u.bloom = look.bloom * (remaster ? 0.48f : 0.7f);
    u.bright = remaster ? 0.68f : 0.8f;
    u.sharpening = look.sharpening;
    u.colour = look.colour_strength;
    u.mode = look.colour;
    Push(*v, u, kBright, 1);
    for (int i = 1; i < kLevels; i++) Push(*v, u, kHalve + i - 1, 1 << i);
    for (int i = 1; i < kLevels; i++) Push(*v, u, kDouble + i - 1, 2 << i);
    Push(*v, u, kTogether, 1);
    End();
}
