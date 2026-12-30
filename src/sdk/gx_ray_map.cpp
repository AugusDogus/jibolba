// Nearest-hit queries along parallel sun rays. Keep an overlapping window of
// results on the card so surface shadows, mist and shafts see the same light.
#include "gx_ray_map.h"
#include <algorithm>
#include <span>

namespace gx_sun {
namespace {
const char kRays[] = R"(
struct Bounds { window: vec4f, origin: vec4f, size: vec4f };
struct Face { start: vec4f, inverse: vec4f, rise: vec4f };
@group(0) @binding(0) var<uniform> bounds: Bounds;
@group(0) @binding(1) var<storage, read> cells: array<vec2u>;
@group(0) @binding(2) var<storage, read> links: array<u32>;
@group(0) @binding(3) var<storage, read> faces: array<Face>;

@vertex fn triangle(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
    let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
    return vec4f(p * 2.0 - 1.0, 0.0, 1.0);
}

// One ray through each column. Record a separate hit on leaves so that
// the crown can let light through without losing the rock below it.
@fragment fn trace(@builtin(position) pixel: vec4f) -> @location(0) vec2f {
    let ray = bounds.window.xy + pixel.xy * bounds.window.z;
    let cell = floor((ray - bounds.origin.xy) * bounds.origin.z);
    var hit = vec2f(-65504.0);
    if (any(cell < vec2f(0.0)) || any(cell >= bounds.size.xy)) { return hit; }
    let range = cells[u32(cell.x + cell.y*bounds.size.x)];
    for (var i = range.x; i < range.x + range.y; i++) {
        let face = links[i];
        let a = faces[face].start;
        let inv = faces[face].inverse;
        let p = ray - a.xy;
        let uv = vec2f(dot(inv.xy,p), dot(inv.zw,p));
        if (min(uv.x,uv.y) >= -0.00001 && uv.x + uv.y <= 1.00001) {
            let height = a.z + dot(uv, faces[face].rise.xy);
            if (a.w > 0.0) { hit.y = max(hit.y, height); }
            else { hit.x = max(hit.x, height); }
        }
    }
    return hit;
}
)";

constexpr auto kFormat = wgpu::TextureFormat::RG32Float;
struct Tile {
    Row window;
    wgpu::TextureView view;
};
struct Tracer {
    wgpu::RenderPipeline pipeline;
    wgpu::Buffer cells, links, triangles;
    std::weak_ptr<const Grid> map;
    Tile tiles[2];                      // split views can be far apart
    unsigned next = 0;
} sTracer;

// Upload in small writes, independently of the game's texture staging
// buffers. The largest single array is 12 MB even in the mountain pass.
template<class T>
wgpu::Buffer Upload(const wgpu::Device& device, const wgpu::Queue& queue, const T& array, wgpu::BufferUsage usage)
{
    const auto bytes = std::as_bytes(std::span(array));
    wgpu::BufferDescriptor d;
    d.label = "Sun ray data";
    d.size = bytes.size();
    d.usage = usage | wgpu::BufferUsage::CopyDst;
    auto buffer = device.CreateBuffer(&d);
    constexpr size_t block = 1 << 20;
    for (size_t i = 0; i < bytes.size(); i += block)
        queue.WriteBuffer(buffer, i, bytes.data()+i, std::min(block, bytes.size()-i));
    return buffer;
}
}

void StartTracing(const wgpu::Device& device)
{
    wgpu::ShaderSourceWGSL wgsl;
    wgsl.code = kRays;
    wgpu::ShaderModuleDescriptor shader;
    shader.nextInChain = &wgsl;
    const auto module = device.CreateShaderModule(&shader);
    wgpu::ColorTargetState colour;
    colour.format = kFormat;
    wgpu::FragmentState fragment;
    fragment.module = module;
    fragment.entryPoint = "trace";
    fragment.targetCount = 1;
    fragment.targets = &colour;
    wgpu::RenderPipelineDescriptor d;
    d.label = "Sun rays";
    d.vertex.module = module;
    d.vertex.entryPoint = "triangle";
    d.fragment = &fragment;
    sTracer.pipeline = device.CreateRenderPipeline(&d);
}

wgpu::TextureView Trace(const wgpu::Device& device, const Map& map, const Row& window)
{
    const auto queue = aurora::gfx::queue();
    if (map != sTracer.map.lock()) {
        sTracer.cells = Upload(device,queue,map->cells,wgpu::BufferUsage::Storage);
        sTracer.links = Upload(device,queue,map->links,wgpu::BufferUsage::Storage);
        sTracer.triangles = Upload(device,queue,map->triangles,wgpu::BufferUsage::Storage | wgpu::BufferUsage::Vertex);
        sTracer.map = map;
        for (Tile& tile : sTracer.tiles) tile.window = {};
    }
    for (unsigned i = 0; i < 2; ++i) if (window == sTracer.tiles[i].window) {
        sTracer.next = i+1;
        return sTracer.tiles[i].view;
    }
    Tile& tile = sTracer.tiles[sTracer.next++ % 2];
    // The frame encoder may still refer to an evicted tile in a split
    // view. Only write to a fresh target on this independent submission.
    wgpu::TextureDescriptor texture;
    texture.label = "Sun ray hits";
    texture.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
    texture.size = {1536,1536,1};
    texture.format = kFormat;
    tile.view = device.CreateTexture(&texture).CreateView();
    tile.window = window;
    const std::array bounds{window,map->origin,map->size};
    wgpu::BindGroupEntry entries[4];
    entries[0].buffer = Upload(device,queue,bounds,wgpu::BufferUsage::Uniform);
    entries[1].buffer = sTracer.cells;
    entries[2].buffer = sTracer.links;
    entries[3].buffer = sTracer.triangles;
    for (unsigned i = 0; i < std::size(entries); ++i) entries[i].binding = i;
    wgpu::BindGroupDescriptor bind;
    bind.layout = sTracer.pipeline.GetBindGroupLayout(0);
    bind.entries = entries;
    bind.entryCount = std::size(entries);
    wgpu::RenderPassColorAttachment target;
    target.view = tile.view;
    target.loadOp = wgpu::LoadOp::Clear;
    target.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor d;
    d.label = "Trace sun rays";
    d.colorAttachments = &target;
    d.colorAttachmentCount = 1;
    auto encoder = device.CreateCommandEncoder();
    auto pass = encoder.BeginRenderPass(&d);
    pass.SetPipeline(sTracer.pipeline);
    pass.SetBindGroup(0, device.CreateBindGroup(&bind));
    pass.Draw(3);
    pass.End();
    const auto rays = encoder.Finish();
    queue.Submit(1, &rays);
    return tile.view;
}

// The same rows used for ray intersections can be read as an instance
// stream. No second mesh in memory or per-frame terrain uploads.
void DrawSurfaces(const wgpu::RenderPassEncoder& pass)
{
    if (!sTracer.triangles) return;
    pass.SetVertexBuffer(0, sTracer.triangles);
    pass.Draw(3, uint32_t(sTracer.triangles.GetSize() / sizeof(Grid::Triangle)));
}

void DropMap() { sTracer = Tracer{sTracer.pipeline}; }
void StopTracing() { sTracer = {}; }
}
