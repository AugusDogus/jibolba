// Subdivide in bind space, once per mesh. The original bone loads are kept
// byte for byte, so poses, including the in-between picture, use the game's
// animation. No midpoint may straddle a joint or pull apart a hard crease.
#include "gx_curve.h"
#include "gx_geometry.h"
#include "gx_paint.h"
#include "game/gx.h"
#include "game/texture.h"
#include "port/sdk.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {
using namespace gx_geometry;
using Normal = std::array<int8_t,3>;
using UV = std::array<float,2>;
using Bytes = std::vector<U8>;
constexpr unsigned kVertices = 65535;
// Leave room in Aurora's shared streams for the original draws, including
// split screen. Count the entire replacement even when arrays are reused.
constexpr size_t kCommands = 1450*1024, kArrays = 1024*1024;

struct Shape {
    std::vector<Point> points;
    std::vector<Normal> normals;
    std::vector<UV> uv;
    std::vector<Bytes> commands;
    std::vector<HostBatch> batches;
    size_t bytes = 0;
    size_t Arrays() const { return points.size()*sizeof(Point) + normals.size()*sizeof(Normal) + uv.size()*sizeof(UV); }
};
struct Vertex {
    unsigned bone, point, normal, uv[2];
};
struct Strip {
    std::span<const U8> prefix, vertices;
    unsigned tex, count;
    Vertex At(unsigned i) const
    {
        const U8* p = vertices.data() + i*(5+2*tex);
        Vertex v{p[0],Index(p+1,3),Index(p+3,3)};
        for (unsigned j = 0; j < tex; ++j) v.uv[j] = Index(p+5+2*j,3);
        return v;
    }
};

// Only the layout of lit skins: one position matrix, 16-bit indices,
// zero, one or two texture coordinate sets. Other models use GX unchanged.
struct Layout {
    unsigned low = 0, high = 0;
    bool Next(std::span<const U8>& data, Strip& strip, std::span<uint16_t> slots = {})
    {
        const auto all = data;
        while (!data.empty()) {
            const U8 op = data[0];
            unsigned bytes;
            if (op == 0) bytes = 1;
            else if (op == 8 && data.size() >= 6) {
                bytes = 6;
                unsigned value = Index(&data[2],3)*65536u + Index(&data[4],3);
                if (data[1] == 0x50) low = value;
                if (data[1] == 0x60) high = value;
            } else if (op == 0x10 && data.size() >= 5) {
                bytes = 5 + 4*(Index(&data[1],3)+1);
            } else if (op == 0x20 && !slots.empty()) {
                if (data.size() < 5) return false;
                // LOAD_INDX_A loads twelve words into the position matrix
                // memory. A vertex selects its first four-word row.
                const unsigned dst = Index(&data[3],3);
                const unsigned slot = (dst & 0xfff) / 4;
                if ((dst & 0xf003) != 0xb000 || slot >= slots.size()) return false;
                slots[slot] = Index(&data[1],3);
                bytes = 5;
            } else if (op == 0x61 || (op & ~0x18) == 0x20) bytes = 5;
            else if (op == 0x9b && data.size() >= 3 && low == 0x1e01 && (high == 0 || high == 3 || high == 15)) {
                const unsigned count = Index(&data[1],3);
                const unsigned tex = high == 0 ? 0 : high == 3 ? 1 : 2;
                bytes = count*(5+2*tex);
                if (bytes > data.size()-3) return false;
                strip = {all.first(all.size()-data.size()),data.subspan(3,bytes),tex,count};
                data = data.subspan(3+bytes);
                return true;
            } else return false;
            if (bytes > data.size()) return false;
            data = data.subspan(bytes);
        }
        strip = {all,{},0,0};     // state after the last strip
        return true;
    }
};

void Write(Bytes& to, unsigned value)
{
    to.push_back(U8(value>>8));
    to.push_back(U8(value));
}
struct Triangles {
    Bytes& to;
    unsigned tex, count = 0;
    void Emit(Vertex v)
    {
        to.push_back(U8(v.bone));
        Write(to, v.point);
        Write(to, v.normal);
        for (unsigned i = 0; i < tex; ++i) Write(to, v.uv[i]);
        ++count;
    }
    void Add(Vertex a, Vertex b, Vertex c) { Emit(a); Emit(b); Emit(c); }
};

Point Unit(Point n) { return n * (1 / std::sqrt(std::max(1.e-8f, Dot(n,n)))); }
Point Direction(const Normal& n) { return Unit({float(n[0]),float(n[1]),float(n[2])}); }
Normal Quantize(Point n)
{
    return {int8_t(std::lround(n.x*64)),int8_t(std::lround(n.y*64)),int8_t(std::lround(n.z*64))};
}

struct Rounded {
    Shape& shape;
    std::vector<int> smooth;
    struct Middle { unsigned point, normal; };
    std::unordered_map<unsigned,Middle> edges;
    std::unordered_map<unsigned,unsigned> coords;

    unsigned HalfUV(unsigned a, unsigned b, UV center = {}, float scale = 0.5f)
    {
        if (a == b) return a;
        if (a > b) std::swap(a,b);
        const auto [at,created] = coords.emplace((a<<16)|b, shape.uv.size());
        if (created) {
            UV mid;
            for (int i : {0,1}) mid[i] = center[i]+(shape.uv[a][i]+shape.uv[b][i]-2*center[i])*scale;
            shape.uv.push_back(mid);
        }
        return at->second;
    }

    // The iris is an annulus with two octagonal rims. The normals curve
    // out of the eye, so a cubic along those normals leaves the octagons
    // intact. Fit both circles in their own plane before converting batches.
    // The neighbouring whites and pupil share positions but have other UVs.
    void Iris(const std::vector<Strip>& strips)
    {
        std::vector<Vertex> rings[2];
        for (const Strip& strip : strips) {
            if (strip.count && strip.tex != 1) return;
            for (unsigned i = 0; i < strip.count; ++i) {
                const Vertex v = strip.At(i);
                const auto [u,w] = shape.uv[v.uv[0]];
                auto& ring = rings[std::hypot(u-0.5f,w-0.5f) > 0.3f];
                if (std::none_of(ring.begin(),ring.end(),[&](Vertex p){ return p.point == v.point; })) ring.push_back(v);
                if (ring.size() > 8) return;
            }
        }
        if (rings[0].size() != 8 || rings[1].size() != 8) return;
        for (const auto& ring : rings) {
            Point center{};
            UV origin{};
            for (const Vertex v : ring) {
                center = center+shape.points[v.point]*0.125f;
                for (int i : {0,1}) origin[i] += shape.uv[v.uv[0]][i]*0.125f;
            }
            for (const Vertex a : ring) for (const Vertex b : ring) {
                if (a.point >= b.point || a.bone != b.bone) continue;
                const auto p = shape.points[a.point]-center, q = shape.points[b.point]-center;
                // Only neighbours, separated by 45 degrees, form an arc.
                if (!(std::abs(Dot(Unit(p),Unit(q))-0.707107f) < 0.01f)) continue;
                const float scale = std::sqrt((Dot(p,p)+Dot(q,q))*0.5f/Dot(p+q,p+q));
                const Middle mid{unsigned(shape.points.size()),unsigned(shape.normals.size())};
                if (!edges.emplace((a.point<<16)|b.point,mid).second) continue;
                shape.points.push_back(center+(p+q)*scale);
                const auto normal = Direction(shape.normals[a.normal])+Direction(shape.normals[b.normal]);
                shape.normals.push_back(Quantize(Unit(normal)));
                HalfUV(a.uv[0],b.uv[0],origin,scale);
            }
        }
    }

    // Midpoint on a cubic edge with tangents taken from the two normal
    // planes. Adjacent triangles share it even across texture seams.
    bool Split(Vertex a, Vertex b, Vertex& result, unsigned tex)
    {
        if (a.bone != b.bone || smooth[a.point] < 0 || smooth[b.point] < 0) return false;
        if (a.point > b.point) std::swap(a,b);
        const unsigned key = (a.point<<16)|b.point;
        auto it = edges.find(key);
        if (it == edges.end()) {
            const Point p = shape.points[a.point], d = shape.points[b.point]-p;
            const Point n = Direction(shape.normals[a.normal]), m = Direction(shape.normals[b.normal]);
            const float length2 = Dot(d,d), turn = Dot(n,m);
            if (!(length2 > 0.000016f && length2 < 0.16f && turn > 0.31f && turn < 0.997f)) return false;
            const float x = Dot(n,d), y = Dot(m,d);
            if (x*x > 0.49f*length2 || y*y > 0.49f*length2) return false;
            const Point offset = (m*y - n*x)*0.108f;
            if (Dot(offset,offset) < 0.000000025f) return false;
            const Middle mid{unsigned(shape.points.size()),unsigned(shape.normals.size())};
            shape.points.push_back(p+d*0.5f+offset);
            shape.normals.push_back(Quantize(Unit(n+m)));
            it = edges.emplace(key,mid).first;
        }
        result = {a.bone,it->second.point,it->second.normal};
        for (unsigned i = 0; i < tex; ++i) result.uv[i] = HalfUV(a.uv[i],b.uv[i]);
        return true;
    }

    void Face(Triangles& draw, Vertex a, Vertex b, Vertex c)
    {
        auto same = [](Vertex u, Vertex v) { return u.point == v.point && u.bone == v.bone; };
        if (same(a,b) || same(b,c) || same(a,c)) return;
        Vertex ab{}, bc{}, ca{};
        const bool x = Split(a,b,ab,draw.tex), y = Split(b,c,bc,draw.tex), z = Split(c,a,ca,draw.tex);
        if (x && y && z) {
            draw.Add(a,ab,ca); draw.Add(ab,b,bc); draw.Add(bc,c,ca); draw.Add(ab,bc,ca);
        } else if (x && y) {
            draw.Add(ab,b,bc); draw.Add(a,ab,bc); draw.Add(a,bc,c);
        } else if (y && z) {
            draw.Add(bc,c,ca); draw.Add(b,bc,ca); draw.Add(b,ca,a);
        } else if (z && x) {
            draw.Add(ca,a,ab); draw.Add(c,ca,ab); draw.Add(c,ab,b);
        } else if (x) { draw.Add(a,ab,c); draw.Add(ab,b,c); }
        else if (y) { draw.Add(b,bc,a); draw.Add(bc,c,a); }
        else if (z) { draw.Add(c,ca,b); draw.Add(ca,a,b); }
        else draw.Add(a,b,c);
    }

    bool Convert(const Strip& strip, Bytes& to)
    {
        to.insert(to.end(), strip.prefix.begin(), strip.prefix.end());
        if (!strip.count) return true;
        const size_t start = to.size();
        to.insert(to.end(),{0x93,0,0});    // GX_TRIANGLES, same vertex format
        Triangles draw{to,strip.tex};
        for (unsigned i = 2; i < strip.count; ++i) {
            const auto a = strip.At(i-2), b = strip.At(i-1), c = strip.At(i);
            if (i%2) Face(draw,b,a,c);
            else Face(draw,a,b,c);
            if (draw.count > kVertices || shape.points.size() > kVertices || shape.normals.size() > kVertices ||
                shape.uv.size() > kVertices || to.size() > kCommands) return false;
        }
        if (draw.count == 0) to.resize(start);
        else {
            to[start+1] = U8(draw.count>>8);
            to[start+2] = U8(draw.count);
        }
        return true;
    }
};

std::string_view Painting(const ModelBatch& batch)
{
    const auto* material = batch.material;
    return material && material->count ? gx_paint::Name(material->stages[0].texture) : std::string_view{};
}

bool IsCape(const Model& m, std::string_view paint)
{
    return paint == "tkcape.tga" && std::strncmp(m.name,"Tak",sizeof m.name) == 0;
}

// The shoulders can poke through the back of Tak's collar. Give the
// fabric 12 mm of clearance, tapering to zero at the clasp and first fold.
Point FitCape(Point p)
{
    const float collar = std::clamp((p.y - 0.49f) / 0.087f, 0.f, 1.f);
    const float back = std::clamp((-p.z - 0.01f) / 0.045f, 0.f, 1.f);
    p.z -= 0.012f * collar * back;
    return p;
}

bool Build(Shape& s, const Model& m)
{
    if (!m.positions || !m.normals || !m.texCoords || m.positionCount < 3 || m.positionCount > 8000 ||
        m.normalCount < 1 || m.normalCount > 10000 || m.texCoordCount < 1 || m.texCoordCount > 12000) return false;
    s.points.resize(m.positionCount);
    s.normals.resize(m.normalCount);
    s.uv.resize(m.texCoordCount);
    memcpy(s.points.data(), m.positions, s.points.size()*sizeof(Point));
    memcpy(s.normals.data(), m.normals, s.normals.size()*sizeof(Normal));
    memcpy(s.uv.data(), m.texCoords, s.uv.size()*sizeof(UV));
    Rounded rounded{s,std::vector<int>(s.points.size(),-1)};
    std::vector<std::vector<Strip>> batches;
    Layout layout;
    for (auto* b = m.batches; b; b = b->next) {
        auto& strips = batches.emplace_back();
        const auto paint = Painting(*b);
        const bool cape = IsCape(m,paint);
        std::span<const U8> bytes{(const U8*)b+b->hostList,b->hostListSize};
        while (!bytes.empty()) {
            Strip strip;
            if (!layout.Next(bytes,strip)) return false;
            for (unsigned i = 0; i < strip.count; ++i) {
                const Vertex v = strip.At(i);
                if (v.point >= s.points.size() || v.normal >= s.normals.size()) return false;
                for (unsigned j = 0; j < strip.tex; ++j) if (v.uv[j] >= s.uv.size()) return false;
                int& n = rounded.smooth[v.point];
                if (n == -1) {
                    n = int(v.normal);
                    if (cape) s.points[v.point] = FitCape(s.points[v.point]);
                } else if (n != int(v.normal)) n = -2;
            }
            strips.push_back(strip);
        }
        if (paint == "mj_iris.tga") rounded.Iris(strips);
    }
    for (const auto& strips : batches) {
        Bytes& to = s.commands.emplace_back();
        for (const Strip& strip : strips) if (!rounded.Convert(strip,to)) return false;
        s.bytes += to.size();
        if (s.bytes > kCommands || s.Arrays() > kArrays) return false;
        s.batches.push_back({to.data(),unsigned(to.size())});
    }
    return !rounded.edges.empty();
}

std::unordered_map<unsigned,Shape> sShapes;

// The shadow only needs the coarse mesh. A shared point at a joint can
// belong to two bones, and the game reuses the matrix slots between strips.
struct Caster {
    struct Joint { Point position; unsigned bone; };
    std::vector<Joint> joints;
    std::vector<uint16_t> indices;
    unsigned bones = 0;

    bool Read(const Model& m)
    {
        Layout layout;
        std::array<uint16_t, 32> slots;
        slots.fill(0xffff);
        std::unordered_map<unsigned, uint16_t> placed;
        for (auto* b = m.batches; b; b = b->next) {
            const bool cape = IsCape(m,Painting(*b));
            std::span<const U8> bytes{(const U8*)b + b->hostList, b->hostListSize};
            while (!bytes.empty()) {
                Strip strip;
                if (!layout.Next(bytes,strip,slots)) return false;
                uint16_t a = 0, next = 0;
                for (unsigned i = 0; i < strip.count; ++i) {
                    const Vertex v = strip.At(i);
                    if (v.point >= m.positionCount || v.bone >= slots.size() || slots[v.bone] == 0xffff) return false;
                    const unsigned bone = slots[v.bone];
                    const auto [at, fresh] = placed.try_emplace((bone<<16)|v.point, joints.size());
                    if (fresh) {
                        if (joints.size() == 12000) return false;
                        Joint& j = joints.emplace_back();
                        memcpy(&j.position,(const U8*)m.positions+v.point*sizeof(Point),sizeof(Point));
                        if (cape) j.position = FitCape(j.position);
                        j.bone = bone;
                        bones = std::max(bones, bone+1);
                    }
                    const uint16_t c = at->second;
                    if (i >= 2 && a != next && next != c && a != c) {
                        if (indices.size() >= 60000) return false;
                        indices.insert(indices.end(),{a,next,c});  // both sides cast
                    }
                    a = next;
                    next = c;
                }
            }
        }
        return !indices.empty();
    }
};
std::unordered_map<unsigned,Caster> sCasters;
bool sEnabled;
unsigned sFrame;
size_t sCommands, sArrays;
}

void gx_curve::Shadow::Add(const Model& m, const float* matrices, const float* other, int count)
{
    if (!sEnabled || !m.content || !m.positions || !(m.flags & kModelLit) || !(m.flags & kModelSkinned) ||
        m.positionCount < 500 || m.positionCount > 8000 || !matrices || count < 1) return;
    auto it = sCasters.find(m.content);
    if (it == sCasters.end()) {
        if (sCasters.size() >= 48) return;
        it = sCasters.try_emplace(m.content).first;
        if (!it->second.Read(m)) it->second = {};
    }
    const auto& skin = it->second;
    if (skin.indices.empty() || skin.bones > unsigned(count) || points.size()+skin.joints.size() > 18000 ||
        indices.size()+skin.indices.size() > 90000) return;
    const size_t first = points.size();
    auto pose = [&](std::vector<std::array<float,3>>& out, const float* transforms) {
        out.reserve(first+skin.joints.size());
        for (const auto& joint : skin.joints) {
            const float* a = transforms + joint.bone*12;
            const Point p = joint.position;
            auto row = [&](int i) { return p.x*a[i] + p.y*a[i+1] + p.z*a[i+2] + a[i+3]; };
            out.push_back({row(0),row(4),row(8)});
        }
    };
    if (other && half.empty()) half = points;
    if (other || !half.empty()) pose(half, other ? other : matrices);
    pose(points, matrices);
    indices.reserve(indices.size()+skin.indices.size());
    for (uint16_t i : skin.indices) indices.push_back(uint16_t(first+i));
}

void gx_curve::Begin(unsigned frame, bool enabled)
{
    sEnabled = enabled;
    if (frame != sFrame) {
        sCommands = sArrays = 0;
        sFrame = frame;
    }
}
void gx_curve::End() { sEnabled = false; }
void gx_curve::Clear()
{
    sEnabled = false;
    sShapes.clear();
    sCasters.clear();
    sCommands = sArrays = sFrame = 0;
}

extern "C" const HostBatch* Gx__BindSkin(const Model* m, float distance)
{
    if (!sEnabled || !m->content || !(m->flags & kModelLit) || m->flags & (kModelColors|kModelEnvironmentMap) ||
        !(distance > -1 && distance < 7.5f) || m->positionCount < 500) return nullptr;
    auto it = sShapes.find(m->content);
    if (it == sShapes.end()) {
        if (sShapes.size() >= 32) return nullptr;
        it = sShapes.try_emplace(m->content).first;
        if (!Build(it->second,*m)) it->second = {};
    }
    const Shape& s = it->second;
    if (!s.bytes || sCommands + s.bytes > kCommands || sArrays + s.Arrays() > kArrays) return nullptr;
    sCommands += s.bytes;
    sArrays += s.Arrays();
    Gx__SetModelArray(GX_VA_POS,s.points.data(),s.points.size()*sizeof(Point),sizeof(Point),0);
    Gx__SetModelArray(GX_VA_NRM,s.normals.data(),s.normals.size()*sizeof(Normal),sizeof(Normal),0);
    for (int i = 0; i < 8; ++i) Gx__SetModelArray(GX_VA_TEX0+i,s.uv.data(),s.uv.size()*sizeof(UV),sizeof(UV),0);
    return s.batches.data();
}
