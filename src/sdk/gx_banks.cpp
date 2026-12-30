// Round the silhouettes of packed snow and rock. Loop subdivision, with
// the tangential part of each move removed so long thin triangles don't
// drag their texture sideways. The source mesh remains the collision mesh.
#include "gx_banks.h"
#include "gx_paint.h"
#include "game/gx.h"
#include "game/texture.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace gx_banks {
namespace {
using namespace gx_geometry;
struct Vertex { unsigned point, color, uv; };
struct Face { unsigned batch; Vertex v[3]; };
struct Ring {
    Point normal{}, delta{};
    float shortest = 1000;
    unsigned count = 0;
    bool pinned = false;
};
struct Edge {
    Point normal{}, opposite{};
    unsigned count = 0, middle = 0;
    bool pinned = false;
};
unsigned Pair(unsigned a, unsigned b) { return (std::min(a,b)<<16) | std::max(a,b); }
Point Bend(Point delta, Point n, float limit)
{
    const float length = std::sqrt(Dot(n,n));
    if (!(length > 0.0001f)) return {};
    n = n*(1/length);
    return n*std::clamp(Dot(delta,n),-limit,limit);
}

// Points are shared even across materials. Colours and UVs can be
// different on either side of an edge, so give each its own index.
template<class T, size_t N>
struct Attribute {
    std::vector<std::array<T,N>>& values;
    std::unordered_map<unsigned,unsigned> mids;
    unsigned Half(unsigned a, unsigned b)
    {
        if (a == b) return a;
        auto [it, fresh] = mids.try_emplace(Pair(a,b), values.size());
        if (fresh) {
            std::array<T,N> value;
            for (unsigned i = 0; i < N; ++i) value[i] = T((values[a][i]+values[b][i])*0.5f);
            values.push_back(value);
        }
        return it->second;
    }
};

bool Round(Bank& bank, std::vector<Face>& faces, const std::vector<bool>& fixed, float scale)
{
    std::vector<Ring> rings(bank.points.size());
    for (size_t i=0; i<fixed.size(); ++i) rings[i].pinned = fixed[i];
    std::unordered_map<unsigned,Edge> edges;
    edges.reserve(faces.size()*2);
    for (const auto& f : faces) {
        const auto& p = bank.points;
        const Point a = p[f.v[0].point], b = p[f.v[1].point], c = p[f.v[2].point];
        Point normal = Cross(b-a,c-a);
        const float length = std::sqrt(Dot(normal,normal));
        if (length > 0) normal = normal*(1/length);
        const bool wall = length > 0.0001f && std::abs(normal.y) < 0.72f;
        for (int i = 0; i < 3; ++i) {
            unsigned x = f.v[i].point, y = f.v[(i+1)%3].point;
            auto& ring = rings[x];
            ring.normal = ring.normal + normal;
            ring.delta = ring.delta + (p[y]-p[x]);
            ring.shortest = std::min(ring.shortest,Dot(p[y]-p[x],p[y]-p[x]));
            ++ring.count;
            auto& edge = edges[Pair(x,y)];
            if (!wall || Dot(normal,edge.normal) < -0.08f) edge.pinned = true;
            edge.opposite = edge.opposite + p[f.v[(i+2)%3].point];
            edge.normal = edge.normal + normal;
            ++edge.count;
        }
    }

    // A face shared with a path, an open seam at a sector boundary or
    // a sharp crease holds its two end points in their original places.
    for (auto& [key,edge] : edges) {
        const unsigned a = key>>16, b = key&65535;
        if (edge.count != 2 || edge.pinned || (a < fixed.size() && b < fixed.size() && fixed[a] && fixed[b])) {
            rings[a].pinned = rings[b].pinned = true;
            edge.pinned = true;
        }
    }
    std::vector<Point> points = bank.points;
    for (unsigned i = 0; i < rings.size(); ++i) {
        const auto& v = rings[i];
        if (v.pinned || v.count < 3) continue;
        const float weight = v.count == 3 ? 0.1875f : 0.375f/v.count;
        const float limit = std::min(0.43f*scale,0.19f*std::sqrt(v.shortest));
        points[i] = points[i] + Bend(v.delta*weight,v.normal,limit);
    }
    for (auto& [key,edge] : edges) {
        if (edge.pinned) continue;
        const unsigned a = key>>16, b = key&65535;
        const Point x = bank.points[a], y = bank.points[b];
        const float width = std::sqrt(Dot(x-y,x-y));
        if (width < 1.1f*scale) continue;
        const Point d = (edge.opposite-x-y)*0.125f;
        const Point mid = (x+y)*0.5f + Bend(d,edge.normal,std::min(0.31f*scale,0.12f*width));
        // Flat stretches need no extra vertices. Measure from the new
        // chord, since either end of this edge may have moved as well.
        const Point change = mid-(points[a]+points[b])*0.5f;
        if (Dot(change,change) < 0.000144f) continue;
        if (points.size() == 65535) return false;
        edge.middle = unsigned(points.size());
        points.push_back(mid);
    }
    bank.points.swap(points);

    Attribute<float,2> uv{bank.uv};
    Attribute<U8,4> color{bank.colors};
    std::vector<Face> result;
    result.reserve(faces.size()+2*(bank.points.size()-rings.size()));
    for (const auto& f : faces) {
        Vertex mid[3]{};
        int count = 0, first = 0, last = 0;
        for (int i = 0; i < 3; ++i) {
            const Vertex a = f.v[i], b = f.v[(i+1)%3];
            const auto id = edges.find(Pair(a.point,b.point))->second.middle;
            if (id) {
                mid[i] = {id,color.Half(a.color,b.color),uv.Half(a.uv,b.uv)};
                first = i;
                ++count;
            } else last = i;
        }
        // Rotate so that the first edge is cut, followed by the other cut
        // if there are two. No hanging vertices at a change of detail.
        const int i = count == 2 ? (last+1)%3 : first, j = (i+1)%3, k = (i+2)%3;
        const Vertex a = f.v[i], b = f.v[j], c = f.v[k], ab = mid[i], bc = mid[j], ca = mid[k];
        auto emit = [&](Vertex x, Vertex y, Vertex z) { result.push_back({f.batch,{x,y,z}}); };
        if (count == 0) emit(a,b,c);
        else if (count == 1) { emit(a,ab,c); emit(ab,b,c); }
        else {
            emit(ab,b,bc);
            if (count == 2) { emit(a,ab,c); emit(ab,bc,c); }
            else { emit(a,ab,ca); emit(ca,bc,c); emit(ab,bc,ca); }
        }
    }
    faces.swap(result);
    return faces.size() <= 50000 && bank.colors.size() <= 65535 && bank.uv.size() <= 65535;
}

bool Snow(const ModelBatch& batch)
{
    if (!batch.material || !batch.material->count) return false;
    const auto name = gx_paint::Name(batch.material->stages[0].texture);
    return name == "alpsnow.tga" || name == "alpsnowcliff.tga" || name == "alpsnowclifftop[stone].tga";
}

bool Build(Bank& bank, const Model& m)
{
    if (!m.positions || !m.texCoords || m.colorSetCount != 1 || !m.colorSets || !m.colorSets[0] ||
        m.positionCount < 3 || m.positionCount > 5000 || m.colorCount <= 0 || m.colorCount > 6000 ||
        m.texCoordCount <= 0 || m.texCoordCount > 6000 || m.batchCount <= 0 || m.batchCount > 256) return false;
    bank.points.resize(m.positionCount);
    bank.colors.resize(m.colorCount);
    bank.uv.resize(m.texCoordCount);
    memcpy(bank.points.data(),m.positions,m.positionCount*sizeof(Point));
    memcpy(bank.colors.data(),m.colorSets[0],m.colorCount*4);
    memcpy(bank.uv.data(),m.texCoords,m.texCoordCount*8);
    bank.patches.resize(m.batchCount);
    bank.lists.resize(m.batchCount);
    std::vector<Face> faces;
    std::vector<bool> fixed(m.positionCount);
    unsigned batch = 0;
    for (const auto* b = m.batches; b; b = b->next, ++batch) {
        if (batch >= bank.patches.size() || !b->hostVertices) return false;
        if (!Snow(*b)) {
            // Ice, slides and paths can be a second coat on the exact
            // same triangles. Moving just the snow would expose the rock.
            const U8* v = (const U8*)b+b->hostVertices;
            for (unsigned i = 0; i < b->hostCount; ++i) {
                const unsigned id = Index(v+i*b->hostStride,b->hostFormat&3);
                if (id >= fixed.size()) return false;
                fixed[id] = true;
            }
            continue;
        }
        // One GX strip, 16-bit positions, RGBA and texture coordinates.
        // Retain every byte of GX state in front of it.
        if (b->hostFormat != 0x33 || b->hostStride != 6 || b->hostVertices < b->hostList+3 ||
            b->hostVertices-b->hostList+6*b->hostCount != b->hostListSize || b->hostCount < 3) return false;
        const U8* start = (const U8*)b+b->hostList;
        const U8* indices = (const U8*)b+b->hostVertices;
        if (indices[-3] != 0x99) return false;
        auto& out = bank.patches[batch].commands;
        out.assign(start,indices);
        out[out.size()-3] = 0x91; // GX triangles with the same vertex format
        Vertex a{}, next{};
        for (unsigned i = 0; i < b->hostCount; ++i) {
            const U8* p = indices + 6*i;
            const Vertex c{Index(p,3),Index(p+2,3),Index(p+4,3)};
            if (c.point >= bank.points.size() || c.color >= bank.colors.size() || c.uv >= bank.uv.size()) return false;
            if (i >= 2 && a.point != next.point && a.point != c.point && next.point != c.point) {
                faces.push_back({batch,{i%2 ? next : a,i%2 ? a : next,c}});
                if (faces.size() > 10000) return false;
            }
            a = next;
            next = c;
        }
    }
    if (batch != bank.patches.size() || faces.empty() ||
        !Round(bank,faces,fixed,1) || !Round(bank,faces,fixed,0.5f)) return false;
    for (const Face& f : faces) {
        auto& patch = bank.patches[f.batch];
        if (patch.triangles.size() == 65535/3) return false;
        auto& tri = patch.triangles.emplace_back();
        for (unsigned i = 0; i < 3; ++i) {
            const auto& v = f.v[i];
            tri[i] = U16(v.point);
            for (auto n : {v.point,v.color,v.uv}) {
                patch.commands.push_back(U8(n>>8));
                patch.commands.push_back(U8(n));
            }
        }
    }
    for (unsigned i = 0; i < batch; ++i) {
        auto& patch = bank.patches[i];
        const auto count = patch.triangles.size()*3;
        if (!count) continue;
        auto& list = patch.commands;
        auto* at = list.data()+list.size()-count*6;
        at[-2] = U8(count>>8);
        at[-1] = U8(count);
        bank.lists[i] = {list.data(),unsigned(list.size())};
    }
    return true;
}
std::unordered_map<unsigned,Bank> sBanks;
}

const Bank* Get(const Model& model)
{
    // All but one sector have this layout. The remaining one stores
    // 16-bit colours. Preserve the unidentified flag in the file signature.
    constexpr unsigned flags = kModelColors | kModelColors32 | kModelReceivesShadow | 0x20;
    if (!model.content || model.flags != flags || strncmp(model.name,"RAA_ParentShape Merged",sizeof model.name)) return nullptr;
    auto it = sBanks.find(model.content);
    if (it == sBanks.end()) {
        if (sBanks.size() >= 24) return nullptr;
        it = sBanks.try_emplace(model.content).first;
        if (!Build(it->second,model)) it->second = {};
    }
    return it->second.lists.empty() ? nullptr : &it->second;
}
void Clear() { sBanks.clear(); }

const HostBatch* Bank::Bind() const
{
    Gx__SetModelArray(GX_VA_POS,points.data(),points.size()*sizeof(Point),sizeof(Point),0);
    Gx__SetModelArray(GX_VA_CLR0,colors.data(),colors.size()*4,4,0);
    // Unmodified strips use the same bindings as in Model__DrawBatches.
    for (int i = 0; i < 8; ++i) Gx__SetModelArray(GX_VA_TEX0+i,uv.data(),uv.size()*8,8,0);
    return lists.data();
}
}
