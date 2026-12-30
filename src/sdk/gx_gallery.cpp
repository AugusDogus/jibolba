// The meshes stay on the graphics card. Per view, one small stream of transforms
// is shared by the instances of every kind of model.
#include "gx_scenery.h"
#include "gx_look.h"
#include "gx_finish.h"
#include <aurora/gfx.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <unordered_map>

namespace aurora::gfx::render_worker { void enqueue_work(std::function<void()> work); }

namespace gx_scenery {
namespace {
using namespace aurora;
#include "scenery.inc"

const char kShader[] = R"(
struct Scene {
    camera: mat4x4f,
    proj: vec4f,
    shift: vec2f, time: f32, reversed: f32,
    fog: vec4f, mist: vec3f, playerDepth: f32, sun: vec4f, key: vec4f,
};
@group(0) @binding(0) var<uniform> scene: Scene;
@group(0) @binding(1) var relief: texture_2d<f32>;
@group(0) @binding(2) var brush: sampler;
struct Painted {
    @builtin(position) position: vec4f,
    @location(0) color: vec4f,
    @location(1) normal: vec3f,
    @location(2) eye: vec3f,
    @location(3) glow: f32,
    @location(4) local: vec3f,
    @location(5) @interpolate(flat) surface: u32,
    @location(6) weights: vec4f,
};
@vertex fn place(@location(0) p: vec4f, @location(1) n: vec4f, @location(2) color: vec4f,
                 @location(3) x: vec4f, @location(4) y: vec4f, @location(5) z: vec4f,
                 @location(6) base: vec4f, @location(7) effect: vec4f) -> Painted {
    let axes = mat3x3f(x.xyz, y.xyz, z.xyz);
    // The unused bottom row of the affine transform carries the surface kind.
    let style = u32(x.w) & 7u;
    var point = p.xyz;
    var norm = n.xyz;
    if (style == 3u) {
        let dx = p.x - 0.5;
        let beat = dot(base.xz,vec2f(1.75,3.25));
        let cycle = scene.time * (35.0 + 4.0 * sin(beat)) + beat;
        let bend = (0.46 + 0.65 * sin(cycle) + 0.13 * sin(2.0*cycle)) * sign(dx) * smoothstep(0.024,0.074,abs(dx));
        let hinge = mat2x2f(cos(bend),sin(bend),-sin(bend),cos(bend));
        let wing = hinge * vec2f(dx, 0);
        point.x = 0.5 + wing.x;
        point.y += wing.y * length(x.xyz)/max(length(y.xyz),0.001);
        norm = vec3f(hinge * n.xy, n.z);
    }
    var w = axes * point + base.xyz;
    var rise = y.xyz;
    if (effect.y > 0.0) {
        // A gust travels across whole patches. The tall crowns lag behind
        // the grass and the ends of individual leaves flutter in its wake.
        let root = base.xyz + 0.5*(x.xyz + z.xyz);
        let height = max(length(y.xyz), 0.001);
        let up = y.xyz / height;
        let crown = style == 1u;
        let along = dot(root.xz, vec2f(0.88,0.475));
        let crosswind = dot(root.xz, vec2f(-0.475,0.88));
        let front = scene.time*1.07 - along*0.39 + 0.68*sin(crosswind*0.61 - scene.time*0.47);
        let gust = smoothstep(-0.42,0.94,sin(front));
        let sway = sin(scene.time*2.18 - along*0.67 - min(height,3.0)*0.44);
        let flutter = sin(dot(w.xz, vec2f(3.7,-2.9)) - scene.time*6.1 + p.y*1.4);
        let push = 0.33*sway + gust*(0.91 + 0.24*sway) + select(0.23,0.04,crown)*flutter;
        let turn = 0.31*sin(front*1.61 + crosswind*0.57) + 0.12*flutter;
        let wind = vec3f(0.88*push - 0.475*turn, 0.0, 0.475*push + 0.88*turn);
        let flex = select(min(2.35, 1.0 + 0.86*height), 4.5, crown);
        let bend = (wind - up*dot(up,wind)) * min(effect.y*flex, 0.16*height);
        // Even the buried iris stem reaches 0.177 of its packed box.
        // Bend only above the soil. Shorten the tip along the stem and
        // tilt its normal with the tangent of the same curve.
        let h = max(0.0, p.y - 0.18) / 0.82;
        let drop = up * (0.65*dot(bend,bend)/height);
        w += h*h*(bend - h*drop);
        rise += (h/0.82)*(2.0*bend - 3.0*h*drop);
    }
    let v = (scene.camera * vec4f(w, 1.0)).xyz;
    let d = dot(vec2f(v.z, 1.0), scene.proj.zw);
    let clip = vec4f(scene.proj.xy * v.xy + scene.shift * v.z, select(-v.z + d, -d, scene.reversed > 0), -v.z);
    let spans = vec3f(length(x.xyz), length(y.xyz), length(z.xyz));
    // Normals were measured before packing into the unit cube. Restore
    // that scale first, then use the inverse transpose of the fitted axes.
    let original = vec3f(y.w,z.w,base.w);
    let cofactor = mat3x3f(cross(rise,z.xyz),cross(z.xyz,x.xyz),cross(x.xyz,rise));
    let normal = normalize(cofactor * (norm * original)) * select(1.0,-1.0,dot(x.xyz,cofactor[0]) < 0.0);
    let tint = mix(effect.w, 1.0, n.w);
    // Keep the brushwork large enough to read on distant landmarks.
    let width = max(spans.x, max(spans.y, spans.z));
    let scale = select(1.0, 12.0 / max(width,12.0), style >= 5u);
    var local = p.xyz * spans * scale;
    if (style == 7u) {
        // Baku mapped the entire carving before the door was split. Reuse
        // its coordinates even when a splinter has its own pivot and scale.
        let uv = u32(round(p.w * 65535.0));
        local = vec3f(vec2f(f32(uv & 255u), f32(uv >> 8u)) / 255.0, color.a);
    }
    return Painted(clip, vec4f(color.rgb * tint, effect.x), normal, v, effect.z, local, u32(x.w), vec4f(n.xyz * n.xyz,n.w));
}
fn grain(in: Painted, style: u32) -> vec3f {
    let c = in.color.rgb;
    // Project the same brush layers as the terrain, with the grain running
    // along the trunk. The coordinates move with the object, even in wind.
    let p = in.local * select(0.48, 1.14, style >= 4u);
    let dx = dpdx(p);
    let dy = dpdy(p);
    if (style == 0u || style == 3u) { return c; }
    if (style == 7u) {
        // Long washes of bark and fine, broken fibres. Use the same
        // filtered brush tile as the pines so detail fades with distance.
        let span = vec2f(2.25, 2.04);
        let cuts = textureSampleGrad(relief, brush, p.xy * span, dx.xy * span * 1.22, dy.xy * span * 1.22) - 0.5;
        let fine = textureSampleGrad(relief, brush, p.xy * 4.6, dx.xy * 5.9, dy.xy * 5.9).b - 0.5;
        let marks = clamp(0.83 * cuts.b + 0.28 * fine + 0.45 * cuts.g, -0.38, 0.32);
        let wood = c * (vec3f(0.79,0.755,0.73) + marks) + vec3f(0.033,0.022,0.009) * max(0.0, marks);
        return mix(c, wood, in.local.z);
    }
    let a = textureSampleGrad(relief, brush, p.yz, dx.yz, dy.yz);
    let b = textureSampleGrad(relief, brush, p.xz, dx.xz, dy.xz);
    let d = textureSampleGrad(relief, brush, p.yx, dx.yx, dy.yx);
    let w = in.weights.xyz * in.weights.xyz;
    let h = (w.x*a + w.y*b + w.z*d) / max(0.001,w.x+w.y+w.z) - 0.5;
    if (style == 4u) {
        // Dry brush marks on the stone, with a lighter touch on the facets.
        let gem = smoothstep(0.055,0.12,c.b-c.g);
        return c * (1.0 + h.g * mix(0.88,0.16,gem));
    }
    if (style >= 5u) {
        // Weather the broad stone surfaces. Leave the enamel smooth.
        let marks = select(0.57 * h.g, 1.84 * h.g + 0.53 * h.r, style == 6u);
        return c * (1.0 + marks * (1.0 - in.weights.w));
    }
    let moss = smoothstep(0.015, 0.093, min(c.g-c.r, c.g-c.b));
    let snow = smoothstep(0.33,0.55,c.r);
    var value = mix(h.g*0.99, h.r*1.17, moss);
    var tint = vec3f(0.75,0.90,0.82);
    if (style == 1u) {
        let bark = smoothstep(-0.025, 0.064, c.r - c.g);
        value = mix(mix(1.3*h.r, 1.72*h.b + 0.42*h.g, bark), 0.54*h.a, snow);
        tint = mix(vec3f(0.65,0.72,0.94), vec3f(1.0,0.97,1.14), snow);
    }
    return c * tint * (1.0 + value) + max(value,0.0) * vec3f(0.068,0.052,0.017);
}
@fragment fn paint(in: Painted) -> @location(0) vec4f {
    let style = in.surface & 7u;
    let diffuse = grain(in, style);
    // Flying fragments fade using screen coverage so their back
    // faces cannot block the scenery behind them as they disappear.
    var cover = select(1.0, in.color.a, style >= 4u);
    // A loose splinter can pass right through the lens in a smash.
    if (style >= 5u && cover < 1.0) {
        cover *= smoothstep(0.24, 0.64, -in.eye.z);
    }
    if (style == 1u) {
        // A camera can swing through the crown during a jump. Open a
        // sight line through nearby needles, with the same coverage test
        // in every layer so that overlapping branches fade together.
        let center = length(in.eye.xy*scene.proj.xy / max(0.01,-in.eye.z) - scene.shift);
        cover = max(smoothstep(0.24,0.62,center),smoothstep(0.62*scene.playerDepth,scene.playerDepth,-in.eye.z));
    }
    if (cover < 1.0) {
        let noise = fract(52.9829189 * fract(dot(floor(in.position.xy),vec2f(0.06711056,0.00583715))));
        if (cover <= noise) { discard; }
    }
    let n = normalize(in.normal);
    let light = normalize(vec3f(scene.sun.x, 1.0, scene.sun.y));
    let direction = normalize(-(transpose(scene.camera) * vec4f(in.eye, 0.0)).xyz);
    let wrap = clamp(dot(n, light) * 0.63 + 0.45, 0.0, 1.0);
    let rim = pow(1.0 - min(1.0, abs(dot(n, direction))), 3.0);
    let wax = pow(max(0.0, dot(n, normalize(direction + light))), 22.0);
    let day = mix(scene.sun.z,1.0,0.76 * in.glow);
    let sky = mix(vec3f(0.54, 0.56, 0.65), vec3f(0.75, 0.88, 0.93), 0.5 * n.y + 0.5) *
              mix(vec3f(0.66,0.73,0.90),vec3f(1),day);
    let key = mix(scene.key.rgb,vec3f(1,0.85,0.53),in.glow * 0.70) * wrap * (0.35 + 0.13 * day);
    var c = diffuse * (sky + key + 0.19 * in.glow);
    c += (0.037 + 0.18 * in.glow) * vec3f(1,0.91,0.65) * (rim * wrap + wax);
    // Luminous paint keeps the animal emblems and tower lenses legible
    // in shadow. The tower is drawn without fog in the original scene.
    c = mix(c, diffuse * 1.13, in.weights.w);
    let fog = scene.fog;
    if ((in.surface & 8u) == 0u && fog.x != fog.y && fog.z != fog.w) {
        let d = select(1.0-in.position.z, in.position.z, scene.reversed > 0);
        let distance = fog.z * fog.w / (fog.z + d * (fog.w - fog.z));
        c = mix(c, scene.mist.rgb, saturate((distance - fog.x) / (fog.y - fog.x)));
    }
    return vec4f(c, select(in.color.a, 1.0, style >= 4u));
}
)";

struct Uniforms {
    Matrix camera;
    float proj[4], shift[2], time, reversed, fog[4], mist[3], playerDepth;
    gx_sun::Light light;
};
struct Instance {
    Matrix transform;
    float alpha, wind, glow, tint;
};
struct DrawCall {
    gfx::Range uniforms, instances;
    float view[4];
    uint32_t offset, count, base;
};
gfx::DrawTypeId sDraw;
struct Gallery {
    wgpu::ShaderModule shader;
    wgpu::Buffer vertices, indices;
    wgpu::TextureView relief;
    wgpu::Sampler brush;
    wgpu::BindGroupLayout bind;
    wgpu::PipelineLayout layout;
    std::unordered_map<uint64_t, wgpu::RenderPipeline> pipelines;
} sGallery;

wgpu::Buffer Upload(const wgpu::Device& device, const void* bytes, size_t length, wgpu::BufferUsage usage)
{
    wgpu::BufferDescriptor desc;
    desc.label = "Scenery";
    desc.size = length;
    desc.usage = usage;
    desc.mappedAtCreation = true;
    auto buffer = device.CreateBuffer(&desc);
    memcpy(buffer.GetMappedRange(), bytes, length);
    buffer.Unmap();
    return buffer;
}

wgpu::RenderPipeline Pipeline(const wgpu::Device& device, const gfx::RenderTargetLayout& layout)
{
    wgpu::VertexAttribute attrs[8];
    for (int i = 0; i < 8; ++i) {
        attrs[i].shaderLocation = i;
        attrs[i].format = i == 0 ? wgpu::VertexFormat::Unorm16x4 : i == 1 ? wgpu::VertexFormat::Snorm8x4 :
                          i == 2 ? wgpu::VertexFormat::Unorm8x4 : wgpu::VertexFormat::Float32x4;
        attrs[i].offset = i == 0 ? 0 : i == 1 ? 8 : i == 2 ? 12 : (i - 3) * 16;
    }
    wgpu::VertexBufferLayout buffers[2];
    buffers[0].attributes = attrs;
    buffers[0].attributeCount = 3;
    buffers[0].arrayStride = 16;
    buffers[1].stepMode = wgpu::VertexStepMode::Instance;
    buffers[1].attributes = attrs + 3;
    buffers[1].attributeCount = 5;
    buffers[1].arrayStride = sizeof(Instance);

    wgpu::BlendState blend;
    blend.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::SrcAlpha, wgpu::BlendFactor::OneMinusSrcAlpha};
    blend.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
    wgpu::ColorTargetState targets[gfx::MaxColorAttachments];
    for (uint32_t i = 0; i < layout.colorAttachmentCount; ++i) {
        targets[i].format = layout.colorAttachments[i].format;
        if (i == gfx::SceneColorAttachmentIndex) targets[i].blend = &blend;
        else targets[i].writeMask = wgpu::ColorWriteMask::None;
    }
    wgpu::FragmentState fragment;
    fragment.module = sGallery.shader;
    fragment.entryPoint = "paint";
    fragment.targetCount = layout.colorAttachmentCount;
    fragment.targets = targets;
    wgpu::DepthStencilState depth;
    depth.format = layout.depthStencilFormat;
    depth.depthWriteEnabled = wgpu::OptionalBool::True;
    depth.depthCompare = gfx::uses_reversed_z() ? wgpu::CompareFunction::GreaterEqual : wgpu::CompareFunction::LessEqual;
    wgpu::RenderPipelineDescriptor d;
    d.label = "Scenery";
    d.layout = sGallery.layout;
    d.vertex.module = sGallery.shader;
    d.vertex.entryPoint = "place";
    d.vertex.bufferCount = 2;
    d.vertex.buffers = buffers;
    d.depthStencil = &depth;
    d.fragment = &fragment;
    d.multisample.count = layout.sampleCount;
    return device.CreateRenderPipeline(&d);
}

void UploadRelief(const wgpu::Device& device)
{
    const auto map = gx_finish::ReliefMap();
    wgpu::TextureDescriptor d;
    d.label = "Scenery brushwork";
    d.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
    d.size = {uint32_t(map.width), uint32_t(map.height), 1};
    d.mipLevelCount = map.levels;
    d.format = wgpu::TextureFormat::RGBA8Unorm;
    wgpu::TexelCopyTextureInfo to;
    to.texture = device.CreateTexture(&d);
    auto size = d.size;
    const auto* data = map.pixels.data();
    for (to.mipLevel = 0; to.mipLevel < d.mipLevelCount; ++to.mipLevel) {
        wgpu::TexelCopyBufferLayout from;
        from.bytesPerRow = 4 * size.width;
        from.rowsPerImage = size.height;
        const auto bytes = from.bytesPerRow * size.height;
        gfx::queue().WriteTexture(&to, data, bytes, &from, &size);
        data += bytes;
        size.width /= 2;
        size.height /= 2;
    }
    sGallery.relief = to.texture.CreateView();
    wgpu::SamplerDescriptor sampler;
    sampler.addressModeU = sampler.addressModeV = wgpu::AddressMode::Repeat;
    sampler.magFilter = sampler.minFilter = wgpu::FilterMode::Linear;
    sampler.mipmapFilter = wgpu::MipmapFilterMode::Linear;
    sGallery.brush = device.CreateSampler(&sampler);
}

void Make(const wgpu::Device& device, const gfx::RenderTargetLayout& layout)
{
    wgpu::ShaderSourceWGSL wgsl;
    wgsl.code = kShader;
    wgpu::ShaderModuleDescriptor module;
    module.nextInChain = &wgsl;
    sGallery.shader = device.CreateShaderModule(&module);
    sGallery.vertices = Upload(device, kVertices, sizeof kVertices, wgpu::BufferUsage::Vertex);
    sGallery.indices = Upload(device, kIndices, sizeof kIndices, wgpu::BufferUsage::Index);
    UploadRelief(device);
    wgpu::BindGroupLayoutEntry entries[3];
    entries[0].visibility = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
    entries[0].buffer.type = wgpu::BufferBindingType::Uniform;
    entries[1].binding = 1;
    entries[1].visibility = wgpu::ShaderStage::Fragment;
    entries[1].texture.sampleType = wgpu::TextureSampleType::Float;
    entries[2].binding = 2;
    entries[2].visibility = wgpu::ShaderStage::Fragment;
    entries[2].sampler.type = wgpu::SamplerBindingType::Filtering;
    wgpu::BindGroupLayoutDescriptor bind;
    bind.entryCount = 3;
    bind.entries = entries;
    sGallery.bind = device.CreateBindGroupLayout(&bind);
    wgpu::PipelineLayoutDescriptor desc;
    desc.bindGroupLayoutCount = 1;
    desc.bindGroupLayouts = &sGallery.bind;
    sGallery.layout = device.CreatePipelineLayout(&desc);
    sGallery.pipelines[layout.key] = Pipeline(device, layout);
}

void Paint(const gfx::DrawContext& c, const wgpu::RenderPassEncoder& pass, const void* data, size_t, void*)
{
    DrawCall call;
    memcpy(&call, data, sizeof call);
    const auto& target = c.layout.colorAttachments[gfx::SceneColorAttachmentIndex];
    const float* view = call.view;
    const uint32_t x = uint32_t(lroundf(view[0] * target.width)), y = uint32_t(lroundf(view[1] * target.height));
    const uint32_t x1 = std::min(target.width, uint32_t(lroundf((view[0] + view[2]) * target.width)));
    const uint32_t y1 = std::min(target.height, uint32_t(lroundf((view[1] + view[3]) * target.height)));
    if (x1 <= x || y1 <= y) return;
    auto& pipeline = sGallery.pipelines[c.layout.key];
    if (!pipeline) pipeline = Pipeline(c.device, c.layout);
    wgpu::BindGroupEntry entries[3];
    entries[0].buffer = c.uniformBuffer;
    entries[0].offset = call.uniforms.offset;
    entries[0].size = sizeof(Uniforms);
    entries[1].binding = 1;
    entries[1].textureView = sGallery.relief;
    entries[2].binding = 2;
    entries[2].sampler = sGallery.brush;
    wgpu::BindGroupDescriptor bind;
    bind.layout = sGallery.bind;
    bind.entryCount = 3;
    bind.entries = entries;
    pass.SetViewport(x, y, x1 - x, y1 - y, 0, 1);
    pass.SetScissorRect(x, y, x1 - x, y1 - y);
    pass.SetPipeline(pipeline);
    pass.SetBindGroup(0, c.device.CreateBindGroup(&bind));
    pass.SetVertexBuffer(0, sGallery.vertices);
    pass.SetVertexBuffer(1, c.vertexBuffer, call.instances.offset, call.instances.size);
    pass.SetIndexBuffer(sGallery.indices, wgpu::IndexFormat::Uint16);
    pass.DrawIndexed(call.count, call.instances.size / sizeof(Instance), call.offset, call.base);
}
}

const Mesh* Find(std::string_view name)
{
    const auto* at = std::lower_bound(std::begin(kMeshes), std::end(kMeshes), name, [](const Mesh& m, std::string_view n) { return m.name < n; });
    return at != std::end(kMeshes) && at->name == name ? at : nullptr;
}

const wgpu::TextureView& Relief() { return sGallery.relief; }
const wgpu::Sampler& Brush() { return sGallery.brush; }

void Start()
{
    if (sDraw) return;
    sDraw = gfx::register_draw_type({.label = "Scenery", .draw = Paint});
    gfx::render_worker::enqueue_work([layout = gfx::scene_render_target_layout()] { Make(gfx::device(), layout); });
}

void Draw(const Batch& batch, bool halfway, const float* view, const float* p, const GxSceneFog& f)
{
    if (batch.models.empty()) return;
    const World& w = batch.world;
    const Uniforms u = {halfway ? w.halfCamera : w.camera, {p[0], p[2], p[4], p[5]}, {p[1],p[3]}, w.time - (halfway ? 1.f / 60 : 0),
                        gfx::uses_reversed_z() ? 1.f : 0.f, {f.start, f.end, f.nearZ, f.farZ}, {f.color[0], f.color[1], f.color[2]},
                        halfway ? w.halfPlayerDepth : w.playerDepth, w.light};
    DrawCall call = {};
    call.uniforms = gfx::push_uniform((const uint8_t*)&u, sizeof u);
    if (!call.uniforms.size) return;
    std::copy_n(view, 4, call.view);
    static std::vector<Instance> groups[std::size(kMeshes)];
    for (const auto& model : batch.models) {
        auto& group = groups[model.mesh - kMeshes];
        group.push_back({halfway ? model.half : model.world, model.alpha, model.wind, model.glow, model.tint});
        auto& matrix = group.back().transform;
        // Three low bits select brushwork. Bit 3 bypasses scene fog.
        matrix[3] = float(unsigned(model.surface) | (model.fog ? 0u : 8u));
        for (int i = 0; i < 3; ++i) matrix[7+i*4] = model.mesh->bounds[3+i];
    }
    for (size_t i = 0; i < std::size(kMeshes); ++i) {
        auto& group = groups[i];
        if (group.empty()) continue;
        call.instances = gfx::push_verts((const uint8_t*)group.data(), group.size() * sizeof(Instance), 4);
        call.offset = kMeshes[i].first;
        call.count = kMeshes[i].count;
        call.base = kMeshes[i].base;
        if (call.instances.size) gfx::push_custom_draw(sDraw, &call, sizeof call);
        group.clear();
    }
}

void Forget()
{
    if (sDraw) gfx::unregister_draw_type(sDraw);
    sDraw = 0;
    sGallery = {};
    Clear();
}
}
