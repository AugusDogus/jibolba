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

// The V coordinate runs across the painted falls, even where the sheet
// bends over a lip. These lists have one byte each for position and UV
// with an 8 or 16 bit colour index in between.
uint8_t Across(const Model& m, const ModelBatch& b, const U8* v)
{
    if (!m.texCoords || !((b.hostFormat == 0x22 && b.hostStride == 3) ||
                           (b.hostFormat == 0x32 && b.hostStride == 4))) return 0;
    const int i = v[b.hostStride-1];
    if (i >= m.texCoordCount) return 0;
    float t;
    memcpy(&t,(const U8*)m.texCoords + 8*i + 4,sizeof t);
    return t >= 0 && t <= 1 ? uint8_t(1 + std::round(t*126)) : 0;
}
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
        const bool falls = n == "fallswatera.tga";
        if (!froth && !falls && n != "rr1rvrwtra.tga" && n != "rr2rvrwtra.tga" &&
            n != "swampmuck.tga" && n != "anmlbwater.tga") continue;
        if (shared.empty()) shared.resize(std::min(m.positionCount,65536), kRestart);
        if (strips.size() + b->hostCount + 1 > kIndices) return rollback();
        const uint8_t spray = falls ? Byte(alpha) : 0;
        const auto* v = (const U8*)b + b->hostVertices;
        for (unsigned i = 0; i < b->hostCount; ++i, v += b->hostStride) {
            const unsigned id = Index(v,b->hostFormat & 3);
            if (id >= shared.size()) return rollback();
            auto& index = shared[id];
            const Corner c = Read(m, *b, v, world);
            // The upper layer's alpha paints whitecaps. Even between
            // them the current underneath still reflects the sky.
            const auto coverage = Byte(froth ? alpha : alpha * c.coverage);
            const uint8_t across = falls ? Across(m,*b,v) : 0;
            if (index == kRestart || vertices[index].surface[3] != coverage ||
                vertices[index].surface[1] != across) {
                if (vertices.size() == kPoints) return rollback();
                index = uint16_t(vertices.size());
                vertices.push_back({c.p.x,c.p.y,c.p.z,{spray,across,0,coverage}});
            }
            // A river crest throws less spray than a full waterfall.
            // Keep the strongest whitecap where paint changes at a seam.
            if (froth && c.coverage >= 0.5f) {
                auto& mist = vertices[index].surface[0];
                mist = std::max(mist,Byte(0.55f*alpha*c.coverage));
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
    reflectionCount = uint32_t(strips.size());
    if (vertices.empty()) return;
    struct Current {
        Point normal{};
        bool receives = false, continues = false;
    };
    std::vector<Current> current(vertices.size());
    auto point = [&](unsigned i) {
        const auto& v = vertices[i];
        return Point{v.x,v.y,v.z};
    };
    uint16_t a = kRestart, b = kRestart;
    for (uint16_t c : strips) {
        if (a != kRestart && b != kRestart && c != kRestart && a != b && b != c && a != c) {
            Point n = Cross(point(b)-point(a),point(c)-point(a));
            if (n.y < 0) n = n * -1;
            const float area2 = Dot(n,n);
            if (n.y*n.y > 0.25f*area2) {
                for (auto id : {a,b,c}) current[id].normal = current[id].normal+n;
            }
            if (area2 > 0.0001f) {
                // A gentler downhill run can continue a steep drop. Only
                // start spray on faces treated as falls by reflect_water.
                const bool steep = n.y*n.y < 0.61f*0.61f*area2;
                // Bottom vertices often have zero alpha. Follow the wet
                // triangle above them, stopping at the first level reach.
                const auto [low,high] = std::minmax({vertices[a].y,vertices[b].y,vertices[c].y});
                const bool wet = vertices[a].surface[3] || vertices[b].surface[3] || vertices[c].surface[3];
                for (auto id : {a,b,c}) {
                    const auto& v = vertices[id];
                    if (!v.surface[0]) continue;
                    if (steep && wet && high-v.y >= 0.65f) current[id].receives = true;
                    if (v.y-low > 0.45f) current[id].continues = true;
                }
            }
        }
        a = b;
        b = c;
    }
    // Append only after all original strips fit. Normal Y occupies bytes
    // 128..255. Use 1..127 for the fall coordinate and 0 for a spray quad.
    for (size_t i = 0; i < current.size(); ++i) {
        auto& flow = vertices[i].surface;
        const auto spray = flow[0];
        const auto& d = current[i];
        const auto n = d.normal;
        const float area = std::sqrt(Dot(n,n));
        const auto v = area > 0.000001f ? n*(0.5f/area) : Point{0,0.5f,0};
        flow = {Byte(v.x+0.5f),flow[1] ? flow[1] : Byte(v.y+0.5f),Byte(v.z+0.5f),flow[3]};
        if (!d.receives || d.continues || vertices.size()+4 > kPoints || strips.size()+5 > kIndices) continue;
        const auto p = point(i);
        for (int j = 0; j < 4; ++j) {
            strips.push_back(uint16_t(vertices.size()));
            vertices.push_back({p.x,p.y,p.z,{uint8_t((j&1)*255),0,uint8_t((j>>1)*255),spray}});
        }
        strips.push_back(kRestart);
    }
}
}
