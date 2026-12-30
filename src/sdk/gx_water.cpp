// Bounds for the second layer on water. Leave the game's waves, currents,
// ripples and splashes in place and follow the very same triangles.
#include "gx_scenery.h"
#include "gx_geometry.h"
#include "gx_paint.h"
#include "game/texture.h"
#include "port/sdk.h"
#include <algorithm>

namespace gx_scenery {
using namespace gx_geometry;
namespace {
// Both halves of split screen share the stream buffers with the console draws.
constexpr size_t kPoints = 24000, kIndices = 80000;
constexpr uint16_t kRestart = 0xffff;
uint8_t Byte(float f) { return uint8_t(std::clamp(f,0.f,1.f)*255+0.5f); }
}

void Water::ModelSurface(const Model& m, const float* world, float alpha)
{
    if (!m.positions || !m.content || m.positionCount < 3) return;
    // The main current in Bedlam Falls has over 30,000 strip corners
    // for fewer than 10,000 positions. Share them across batches or
    // the last bends lose their reflections.
    std::vector<uint16_t> shared;
    const auto start = vertices.size(), first = strips.size();
    auto rollback = [&] {
        vertices.resize(start);
        strips.resize(first);
    };
    for (const ModelBatch* b = m.batches; b; b = b->next) {
        if (!b->hostVertices || !b->material || !b->material->count || b->hostCount < 3) continue;
        const auto n = gx_paint::Name(b->material->stages[0].texture);
        // In the rapids, the upper current rises above the middle one
        // along the banks. Both can be the nearest surface. Skip the bed.
        const bool froth = n == "rr1rvrwtrb.tga" || n == "rr2rvrwtrb.tga";
        if (!froth && n != "fallswatera.tga" && n != "rr1rvrwtra.tga" && n != "rr2rvrwtra.tga" &&
            n != "swampmuck.tga" && n != "anmlbwater.tga") continue;
        if (shared.empty()) shared.resize(std::min(m.positionCount,65536), kRestart);
        if (strips.size() + b->hostCount + 1 > kIndices) return rollback();
        const auto* v = (const U8*)b + b->hostVertices;
        for (unsigned i = 0; i < b->hostCount; ++i, v += b->hostStride) {
            const unsigned id = Index(v,b->hostFormat & 3);
            if (id >= shared.size()) return rollback();
            auto& index = shared[id];
            const Corner c = Read(m, *b, v, world);
            // The upper layer's alpha paints whitecaps. Even between
            // them the current underneath still reflects the sky.
            const auto coverage = Byte(froth ? alpha : alpha * c.coverage);
            if (index == kRestart || vertices[index].surface[3] != coverage) {
                if (vertices.size() == kPoints) return rollback();
                index = uint16_t(vertices.size());
                vertices.push_back({c.p.x,c.p.y,c.p.z,{0,0,0,coverage}});
            }
            strips.push_back(index);
        }
        strips.push_back(kRestart);
    }
}

void Water::Grid(const VertexBuffer& buffer, int width, int height, const float* world)
{
    if (!buffer.data || buffer.stride < 12 || width < 2 || height < 2 || size_t(width)*height != size_t(buffer.count)) return;
    if (vertices.size() + buffer.count > kPoints || strips.size() + (2*width+1)*(height-1) > kIndices) return;
    const int base = int(vertices.size());
    for (int i = 0; i < buffer.count; ++i) {
        Point p;
        memcpy(&p, buffer.data + i*buffer.stride, sizeof p);
        p = Transform(p, world);
        vertices.push_back({p.x,p.y,p.z,{0,0,0,255}});
    }
    for (int y = 1; y < height; ++y) {
        const int row = base + y*width;
        for (int x = 0; x < width; ++x) {
            strips.push_back(uint16_t(row+x-width));
            strips.push_back(uint16_t(row+x));
        }
        strips.push_back(kRestart);
    }
}

// Reflect about a continuous normal as the current rolls over a ridge.
// The cross product weights each face by area and the sign keeps the
// two windings of a strip together. Waterfalls have their own shading.
void Water::Smooth()
{
    if (vertices.empty()) return;
    std::vector<Point> normals(vertices.size());
    auto point = [&](unsigned i) {
        const auto& v = vertices[i];
        return Point{v.x,v.y,v.z};
    };
    uint16_t a = kRestart, b = kRestart;
    for (uint16_t c : strips) {
        if (a != kRestart && b != kRestart && c != kRestart && a != b && b != c && a != c) {
            Point n = Cross(point(b)-point(a),point(c)-point(a));
            if (n.y < 0) n = n * -1;
            if (n.y*n.y > 0.25f*Dot(n,n))
                for (auto id : {a,b,c}) normals[id] = normals[id]+n;
        }
        a = b;
        b = c;
    }
    for (size_t i = 0; i < vertices.size(); ++i) {
        auto& flow = vertices[i].surface;
        const auto n = normals[i];
        const float area = std::sqrt(Dot(n,n));
        const auto v = area > 0.000001f ? n*(0.5f/area) : Point{0,0.5f,0};
        flow = {Byte(v.x+0.5f),Byte(v.y+0.5f),Byte(v.z+0.5f),flow[3]};
    }
}
}
