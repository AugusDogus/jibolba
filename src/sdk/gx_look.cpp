// The Look: darker corners (ambient occlusion from the depth of the picture), a glow around bright places, colours and sharpening. They are passes of our own through
// Aurora's interface for that (aurora/gfx.hpp), for each view of the scene when it is complete and before the game draws menus, texts and the jar over it.
// Taken over from the older app (runtime/src/look.cpp) and made for views that cover a part of the screen.
//   1. Aurora copies the colours and the depth of the picture so far, one sample for each pixel
//   2. between its passes: occlusion and its smoothing at half the size; the bright places, three times halved and added up again
//   3. a draw over the view puts them together
// Distance from depth: GX has z = (p4 * v + p5) / -v from -1 to 0 for a point at v, Aurora keeps -z, 1 near and 0 far. So the distance is p5 / (p4 - depth).
#include "gx_look.h"
#include <aurora/gfx.hpp>
#include <dolphin/gx/GXAurora.h>
#include <math.h>
#include <string.h>
#include <algorithm>
#include <unordered_map>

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
  mode: f32, _pad: f32,
};
@group(0) @binding(0) var<uniform> u: U;
@group(0) @binding(1) var source: texture_2d<f32>;
@group(0) @binding(2) var depths: texture_2d<f32>;
@group(0) @binding(3) var occlusion: texture_2d<f32>;
@group(0) @binding(4) var glow: texture_2d<f32>;
@group(0) @binding(5) var linear: sampler;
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
  c = c * mix(1.0, textureSampleLevel(occlusion, linear, in.uv, 0.0).r, u.occlusion) + textureSampleLevel(glow, linear, in.uv, 0.0).rgb * u.bloom;
  c = mix(c, coloured(c), u.colour);
  return vec4f(clamp(c, vec3f(0.0), vec3f(1.0)), old.a);
}
)";

struct Uniforms { float size[4], view[4], proj[4], shift[2], radius, occlusion, bloom, bright, sharpening, colour, step[2], mode, pad; };

const int kLevels = 4;                  // of the glow; the first has half the size of the picture
enum Pass { kOcclude, kSmooth, kBright, kHalve, kDouble = kHalve + kLevels - 1, kTogether = kDouble + kLevels - 1, kPasses };

// One view of one picture. Aurora's drawing thread uses it up to two pictures after the game's thread has filled it in.
struct View {
    wgpu::TextureView colour, depth;
    uint32_t width, height, left, top, right, bottom;
    bool glows;
    gfx::Range uniforms[kPasses];
};
View sViews[16];
uint32_t sNext;
gfx::EncoderTaskId sTask;
gfx::DrawTypeId sDraw;

// All below belongs to the drawing thread.
struct Made {
    wgpu::ShaderModule shader;
    wgpu::BindGroupLayout layout;
    wgpu::PipelineLayout pipeline_layout;
    wgpu::Sampler sampler;
    wgpu::RenderPipeline passes[kPasses];                           // kHalve and kDouble only at their first place
    std::unordered_map<uint64_t, wgpu::RenderPipeline> together;    // for each kind of picture that Aurora draws to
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

wgpu::TextureView OneColour(const gfx::EncoderTaskContext& c, uint8_t value)
{
    wgpu::TextureDescriptor d;
    d.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
    d.size = { 1, 1, 1 };
    d.format = wgpu::TextureFormat::RGBA8Unorm;
    wgpu::Texture texture = c.device.CreateTexture(&d);
    const uint8_t pixel[4] = { value, value, value, 255 };
    wgpu::TexelCopyTextureInfo to;
    to.texture = texture;
    wgpu::TexelCopyBufferLayout from;
    from.bytesPerRow = 4;
    from.rowsPerImage = 1;
    c.queue.WriteTexture(&to, pixel, sizeof pixel, &from, &d.size);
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

void Make(const gfx::EncoderTaskContext& c)
{
    WGPUShaderSourceWGSL source = WGPU_SHADER_SOURCE_WGSL_INIT;
    source.code = { kShader, sizeof kShader - 1 };
    WGPUShaderModuleDescriptor module = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
    module.nextInChain = &source.chain;
    sMade.shader = wgpu::ShaderModule::Acquire(wgpuDeviceCreateShaderModule(c.device.Get(), &module));      // not by the C++ name, which Aurora's files have for gx_lighting.cpp
    wgpu::BindGroupLayoutEntry entries[6] = {};
    for (uint32_t i = 0; i < 6; i++) {
        entries[i].binding = i;
        entries[i].visibility = wgpu::ShaderStage::Fragment;
        if (i > 0 && i < 5) entries[i].texture.sampleType = i == 2 ? wgpu::TextureSampleType::UnfilterableFloat : wgpu::TextureSampleType::Float;
    }
    entries[0].buffer.type = wgpu::BufferBindingType::Uniform;
    entries[5].sampler.type = wgpu::SamplerBindingType::Filtering;
    wgpu::BindGroupLayoutDescriptor layout;
    layout.entryCount = 6;
    layout.entries = entries;
    sMade.layout = c.device.CreateBindGroupLayout(&layout);
    wgpu::PipelineLayoutDescriptor pipeline;
    pipeline.bindGroupLayoutCount = 1;
    pipeline.bindGroupLayouts = &sMade.layout;
    sMade.pipeline_layout = c.device.CreatePipelineLayout(&pipeline);
    wgpu::SamplerDescriptor sampler;
    sampler.magFilter = sampler.minFilter = wgpu::FilterMode::Linear;
    sMade.sampler = c.device.CreateSampler(&sampler);
    const wgpu::TextureFormat plain = wgpu::TextureFormat::RGBA8Unorm, wide = wgpu::TextureFormat::RGBA16Float;
    sMade.passes[kOcclude] = NewPipeline(c.device, "occlude", plain, false);
    sMade.passes[kSmooth] = NewPipeline(c.device, "smooth_occlusion", plain, false);
    sMade.passes[kBright] = NewPipeline(c.device, "bright_places", wide, false);
    sMade.passes[kHalve] = NewPipeline(c.device, "halve", wide, false);
    sMade.passes[kDouble] = NewPipeline(c.device, "double", wide, true);
    sMade.white = OneColour(c, 255);
    sMade.black = OneColour(c, 0);
}

wgpu::BindGroup Bind(const wgpu::Device& device, const wgpu::Buffer& uniforms, gfx::Range range, const wgpu::TextureView& source, const wgpu::TextureView& depth,
    const wgpu::TextureView& occlusion, const wgpu::TextureView& glow)
{
    wgpu::BindGroupEntry entries[6] = {};
    for (uint32_t i = 0; i < 6; i++) entries[i].binding = i;
    entries[0].buffer = uniforms;
    entries[0].offset = range.offset;
    entries[0].size = sizeof(Uniforms);
    entries[1].textureView = source;
    entries[2].textureView = depth;
    entries[3].textureView = occlusion;
    entries[4].textureView = glow;
    entries[5].sampler = sMade.sampler;
    wgpu::BindGroupDescriptor d;
    d.layout = sMade.layout;
    d.entryCount = 6;
    d.entries = entries;
    return device.CreateBindGroup(&d);
}

// Between two passes of Aurora: everything but the draw into the picture.
void Prepare(const gfx::EncoderTaskContext& c, const wgpu::CommandEncoder& commands, const void* payload, size_t, void*)
{
    const View& v = sViews[*(const uint32_t*)payload];
    if (!sMade.shader) Make(c);
    if (sMade.width != v.width || sMade.height != v.height) {
        sMade.width = v.width;
        sMade.height = v.height;
        sMade.occlusion = NewTexture(c.device, v.width / 2, v.height / 2, wgpu::TextureFormat::RGBA8Unorm);
        sMade.smoothed = NewTexture(c.device, v.width / 2, v.height / 2, wgpu::TextureFormat::RGBA8Unorm);
        for (int i = 0; i < kLevels; i++) sMade.glow[i] = NewTexture(c.device, v.width >> (i + 1), v.height >> (i + 1), wgpu::TextureFormat::RGBA16Float);
    }
    // The depth of a texture that is not read may be any that fits; the colours fit where no depth was copied.
    const wgpu::TextureView& depth = v.depth ? v.depth : v.colour;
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
        p.SetBindGroup(0, Bind(c.device, c.uniformBuffer, v.uniforms[uniforms], source, depth, occlusion, sMade.black));
        p.Draw(3);
        p.End();
    };
    if (v.depth) {
        pass(kOcclude, kOcclude, sMade.occlusion, sMade.black, sMade.white);
        pass(kSmooth, kSmooth, sMade.smoothed, sMade.black, sMade.occlusion);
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
    wgpu::RenderPipeline& pipeline = sMade.together[c.layout.key];
    if (!pipeline) {
        wgpu::ColorTargetState targets[gfx::MaxColorAttachments];
        for (uint32_t i = 0; i < c.layout.colorAttachmentCount; i++) {
            targets[i].format = c.layout.colorAttachments[i].format;
            targets[i].writeMask = i == gfx::SceneColorAttachmentIndex ? wgpu::ColorWriteMask::All : wgpu::ColorWriteMask::None;
        }
        wgpu::FragmentState fragment;
        fragment.module = sMade.shader;
        fragment.entryPoint = "together";
        fragment.targetCount = c.layout.colorAttachmentCount;
        fragment.targets = targets;
        wgpu::DepthStencilState depth;
        depth.format = c.layout.depthStencilFormat;
        depth.depthWriteEnabled = wgpu::OptionalBool::False;
        depth.depthCompare = wgpu::CompareFunction::Always;
        wgpu::RenderPipelineDescriptor d;
        d.label = "Look";
        d.layout = sMade.pipeline_layout;
        d.vertex.module = sMade.shader;
        d.vertex.entryPoint = "whole";
        d.depthStencil = depth.format == wgpu::TextureFormat::Undefined ? nullptr : &depth;
        d.multisample.count = c.layout.sampleCount;
        d.fragment = &fragment;
        pipeline = c.device.CreateRenderPipeline(&d);
    }
    pass.SetViewport(0, 0, v.width, v.height, 0, 1);
    pass.SetScissorRect(v.left, v.top, v.right - v.left, v.bottom - v.top);
    pass.SetPipeline(pipeline);
    pass.SetBindGroup(0, Bind(c.device, c.uniformBuffer, v.uniforms[kTogether], v.colour, v.depth ? v.depth : v.colour, v.depth ? sMade.smoothed : sMade.white,
        v.glows ? sMade.glow[0] : sMade.black));
    pass.Draw(3);
}
}

void gx_look::Forget()
{
    if (sTask) gfx::unregister_encoder_task_type(sTask);
    if (sDraw) gfx::unregister_draw_type(sDraw);
    sTask = sDraw = 0;
    for (View& v : sViews) v = View();
    sMade = Made();
}

void gx_look::SceneDrawn(const float* view, const float* p)
{
    const gx_main::Look& look = gx_main::CurrentLook();
    if (look.occlusion <= 0 && look.bloom <= 0 && look.sharpening <= 0 && look.colour_strength <= 0) return;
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
    wanted.depth = look.occlusion > 0 && gfx::uses_reversed_z();
    if (!gfx::resolve_pass(wanted, now) || !now.color) return;
    uint32_t number = sNext++ % (sizeof sViews / sizeof *sViews);
    View& v = sViews[number];
    v.colour = now.color;
    v.depth = now.depth;
    v.width = now.width;
    v.height = now.height;
    v.left = std::min(uint32_t(lroundf(view[0] * now.width)), now.width);
    v.top = std::min(uint32_t(lroundf(view[1] * now.height)), now.height);
    v.right = std::min(uint32_t(lroundf((view[0] + view[2]) * now.width)), now.width);
    v.bottom = std::min(uint32_t(lroundf((view[1] + view[3]) * now.height)), now.height);
    v.glows = look.bloom > 0;
    if (v.left >= v.right || v.top >= v.bottom) return;

    const float w = v.width, h = v.height;
    Uniforms u = { { w, h, 1 / w, 1 / h }, { v.left / w, v.top / h, v.right / w, v.bottom / h }, { p[0], p[2], p[4], p[5] }, { p[1], p[3] } };
    u.radius = 0.55f;               // in the units of the levels
    u.occlusion = look.occlusion * 0.85f;
    u.bloom = look.bloom * 0.7f;
    u.bright = 0.8f;
    u.sharpening = look.sharpening;
    u.colour = look.colour_strength;
    u.mode = look.colour;
    auto push = [&](int pass, float pixels) {       // pixels of the picture between two samples
        u.step[0] = pixels / w;
        u.step[1] = pixels / h;
        v.uniforms[pass] = gfx::push_uniform((const uint8_t*)&u, sizeof u);
    };
    push(kOcclude, 1);
    push(kSmooth, 2);
    push(kBright, 1);
    for (int i = 1; i < kLevels; i++) push(kHalve + i - 1, 1 << i);
    for (int i = 1; i < kLevels; i++) push(kDouble + i - 1, 2 << i);
    push(kTogether, 1);
    if (gfx::push_encoder_task(sTask, &number, sizeof number)) gfx::push_custom_draw(sDraw, &number, sizeof number);
}
