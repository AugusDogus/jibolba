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
};
@group(0) @binding(0) var<uniform> u: U;
@group(0) @binding(1) var source: texture_2d<f32>;
@group(0) @binding(2) var depths: texture_2d<f32>;
@group(0) @binding(3) var occlusion: texture_2d<f32>;
@group(0) @binding(4) var glow: texture_2d<f32>;
@group(0) @binding(5) var linear: sampler;
@group(0) @binding(6) var depths_before: texture_2d<f32>;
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
  let w = smoothstep(u.bright, u.bright + 0.18, dot(c, vec3f(0.2126, 0.7152, 0.0722)));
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
@fragment fn together(in: Corner) -> @location(0) vec4f {
  let px = vec2i(in.pos.xy);
  let old = textureLoad(source, px, 0);
  var c = old.rgb;
  if (u.sharpening > 0.0) {
    let n = textureLoad(source, inside(px - vec2i(0, 1)), 0).rgb;
    let s = textureLoad(source, inside(px + vec2i(0, 1)), 0).rgb;
    let e = textureLoad(source, inside(px + vec2i(1, 0)), 0).rgb;
    let w = textureLoad(source, inside(px - vec2i(1, 0)), 0).rgb;
    c = clamp(c + (c - (n + s + e + w) * 0.25) * u.sharpening * 1.2, min(min(n, s), min(e, w)) * 0.9, max(max(n, s), max(e, w)) * 1.1 + 0.02);
  }
  // The levels of the glow add up to four times the light of a large bright place, like snow. So it only takes a share of what is left up to white: differences
  // in what is bright already stay.
  let g = textureSampleLevel(glow, linear, in.uv, 0.0).rgb * u.bloom;
  c = c + (vec3f(1.0) - c) * g / (vec3f(1.0) + g);
  c = mix(c, coloured(c), u.colour);
  return vec4f(clamp(c, vec3f(0.0), vec3f(1.0)), old.a);
}
)";

struct Uniforms { float size[4], view[4], proj[4], shift[2], radius, occlusion, bloom, bright, sharpening, colour, step[2], mode, again, fog[4], fog_colour[4]; };

const int kLevels = 4;                  // of the glow; the first has half the size of the picture
enum Pass { kOcclude, kSmooth, kDarken, kBright, kHalve, kDouble = kHalve + kLevels - 1, kTogether = kDouble + kLevels - 1, kPasses };

// One round for one view of one picture. Aurora's drawing thread uses it up to two pictures after the game's thread has filled it in.
struct View {
    bool darkens;                       // with the occlusion; otherwise all the rest
    wgpu::TextureView colour, depth, depth_before;
    uint32_t width, height, left, top, right, bottom;
    bool glows;
    gfx::Range uniforms[kPasses];
};
View sViews[64];                        // three rounds for each of two views, also in the pictures in between
uint32_t sNext;
wgpu::TextureView sSolidDepth;          // of the first round for the present view
gfx::EncoderTaskId sTask;
gfx::DrawTypeId sDraw;

// All below belongs to the drawing thread.
struct Made {
    wgpu::ShaderModule shader;
    wgpu::BindGroupLayout layout;
    wgpu::PipelineLayout pipeline_layout;
    wgpu::Sampler sampler;
    wgpu::RenderPipeline passes[kPasses];                           // kHalve and kDouble only at their first place
    std::unordered_map<uint64_t, wgpu::RenderPipeline> darken, together;    // for each kind of picture that Aurora draws to
    wgpu::TextureView white, black;
    uint32_t width = 0, height = 0;
    wgpu::TextureView occlusion, smoothed, glow[kLevels];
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
    wgpu::BindGroupLayoutEntry entries[7] = {};
    for (uint32_t i = 0; i < 7; i++) {
        entries[i].binding = i;
        entries[i].visibility = wgpu::ShaderStage::Fragment;
        if (i > 0 && i != 5) entries[i].texture.sampleType = i == 2 || i == 6 ? wgpu::TextureSampleType::UnfilterableFloat : wgpu::TextureSampleType::Float;
    }
    entries[0].buffer.type = wgpu::BufferBindingType::Uniform;
    entries[5].sampler.type = wgpu::SamplerBindingType::Filtering;
    wgpu::BindGroupLayoutDescriptor layout;
    layout.entryCount = 7;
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
wgpu::RenderPipeline NewDraw(const wgpu::Device& device, const gfx::RenderTargetLayout& layout, bool darkens)
{
    // Darkened by a factor, so that each sample of an edge keeps its own colour for what is drawn over it.
    wgpu::BlendState multiply;
    multiply.color = { wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::Src };
    multiply.alpha = { wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One };
    wgpu::ColorTargetState targets[gfx::MaxColorAttachments];
    for (uint32_t i = 0; i < layout.colorAttachmentCount; i++) {
        targets[i].format = layout.colorAttachments[i].format;
        targets[i].writeMask = i == gfx::SceneColorAttachmentIndex ? wgpu::ColorWriteMask::All : wgpu::ColorWriteMask::None;
        if (darkens && i == gfx::SceneColorAttachmentIndex) targets[i].blend = &multiply;
    }
    wgpu::FragmentState fragment;
    fragment.module = sMade.shader;
    fragment.entryPoint = darkens ? "darken" : "together";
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
    d.depthStencil = depth.format == wgpu::TextureFormat::Undefined ? nullptr : &depth;
    d.multisample.count = layout.sampleCount;
    d.fragment = &fragment;
    return device.CreateRenderPipeline(&d);
}

wgpu::BindGroup Bind(const wgpu::Device& device, const wgpu::Buffer& uniforms, gfx::Range range, const wgpu::TextureView& source, const wgpu::TextureView& depth,
    const wgpu::TextureView& depth_before, const wgpu::TextureView& occlusion, const wgpu::TextureView& glow)
{
    wgpu::BindGroupEntry entries[7] = {};
    for (uint32_t i = 0; i < 7; i++) entries[i].binding = i;
    entries[0].buffer = uniforms;
    entries[0].offset = range.offset;
    entries[0].size = sizeof(Uniforms);
    entries[1].textureView = source;
    entries[2].textureView = depth;
    entries[3].textureView = occlusion;
    entries[4].textureView = glow;
    entries[5].sampler = sMade.sampler;
    entries[6].textureView = depth_before;
    wgpu::BindGroupDescriptor d;
    d.layout = sMade.layout;
    d.entryCount = 7;
    d.entries = entries;
    return device.CreateBindGroup(&d);
}

// A texture that is not read may be any that fits; the colours fit where no depth was copied.
const wgpu::TextureView& DepthOf(const View& v) { return v.depth ? v.depth : v.colour; }
const wgpu::TextureView& DepthBefore(const View& v) { return v.depth_before ? v.depth_before : v.colour; }

// Between two passes of Aurora: everything but the draw into the picture.
void Prepare(const gfx::EncoderTaskContext& c, const wgpu::CommandEncoder& commands, const void* payload, size_t, void*)
{
    const View& v = sViews[*(const uint32_t*)payload];
    if (sMade.width != v.width || sMade.height != v.height) {
        sMade.width = v.width;
        sMade.height = v.height;
        sMade.occlusion = NewTexture(c.device, v.width / 2, v.height / 2, wgpu::TextureFormat::RGBA8Unorm);
        sMade.smoothed = NewTexture(c.device, v.width / 2, v.height / 2, wgpu::TextureFormat::RGBA8Unorm);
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
        pass(kOcclude, kOcclude, sMade.occlusion, sMade.black, sMade.white);
        pass(kSmooth, kSmooth, sMade.smoothed, sMade.black, sMade.occlusion);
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
    wgpu::RenderPipeline& pipeline = (v.darkens ? sMade.darken : sMade.together)[c.layout.key];
    if (!pipeline) pipeline = NewDraw(c.device, c.layout, v.darkens);
    pass.SetViewport(0, 0, v.width, v.height, 0, 1);
    pass.SetScissorRect(v.left, v.top, v.right - v.left, v.bottom - v.top);
    pass.SetPipeline(pipeline);
    pass.SetBindGroup(0, Bind(c.device, c.uniformBuffer, v.uniforms[v.darkens ? kDarken : kTogether], v.colour, DepthOf(v), DepthBefore(v), v.darkens ? sMade.smoothed : sMade.white,
        v.glows ? sMade.glow[0] : sMade.black));
    pass.Draw(3);
}
}

// Compiling takes 0.14 s, and in the first scene the sound would break off for that long. At each start, not only the first: when Aurora has compiled its list, it takes
// everything out of the cache folder that the program has not used until then.
void gx_look::Start()
{
    gfx::render_worker::enqueue_work([layout = gfx::scene_render_target_layout()] {
        Make(gfx::device(), gfx::queue());
        sMade.darken[layout.key] = NewDraw(gfx::device(), layout, true);
        sMade.together[layout.key] = NewDraw(gfx::device(), layout, false);
    });
}

void gx_look::Forget()
{
    if (sTask) gfx::unregister_encoder_task_type(sTask);
    if (sDraw) gfx::unregister_draw_type(sDraw);
    sTask = sDraw = 0;
    for (View& v : sViews) v = View();
    sSolidDepth = nullptr;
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
    return { { w, h, 1 / w, 1 / h }, { v.left / w, v.top / h, v.right / w, v.bottom / h }, { p[0], p[2], p[4], p[5] }, { p[1], p[3] } };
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

void gx_look::SolidDrawn(const float* view, const float* p, const GxSceneFog& fog, bool again)
{
    const gx_main::Look& look = gx_main::CurrentLook();
    if (!again) sSolidDepth = nullptr;
    if (look.occlusion <= 0 || !gfx::uses_reversed_z() || (again && !sSolidDepth)) return;
    View* v = Begin(view, true);
    if (!v) return;
    v->depth_before = sSolidDepth;
    sSolidDepth = again ? nullptr : v->depth;
    Uniforms u = NewUniforms(*v, p);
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

void gx_look::SceneDrawn(const float* view, const float* p)
{
    const gx_main::Look& look = gx_main::CurrentLook();
    if (look.bloom <= 0 && look.sharpening <= 0 && look.colour_strength <= 0) return;
    View* v = Begin(view, false);
    if (!v) return;
    v->glows = look.bloom > 0;
    Uniforms u = NewUniforms(*v, p);
    u.bloom = look.bloom * 0.7f;
    u.bright = 0.8f;
    u.sharpening = look.sharpening;
    u.colour = look.colour_strength;
    u.mode = look.colour;
    Push(*v, u, kBright, 1);
    for (int i = 1; i < kLevels; i++) Push(*v, u, kHalve + i - 1, 1 << i);
    for (int i = 1; i < kLevels; i++) Push(*v, u, kDouble + i - 1, 2 << i);
    Push(*v, u, kTogether, 1);
    End();
}
