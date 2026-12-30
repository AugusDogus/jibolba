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

enum class Detail { None, Hand, Face, Eye };

// The costumes share Tak's bind pose but not all of his bone numbers.
// Use the wrists and chin in that pose, only on the corresponding skin.
Detail Feature(std::string_view name, std::string_view paint, Point p)
{
    const bool tak = name == "Tak" || name == "TakCat" || name == "TakDragon" ||
                     name == "TakEagle" || name == "TakPiranha";
    if (tak) {
        if (paint == "tk_eye.tga") return Detail::Eye;
        if (paint == "tk_head.tga") return Detail::Face;
        if (paint != "tk_skin.tga" && paint != "tk_dragon_skin.tga" &&
            paint != "tk_eagle_skin.tga" && paint != "tk_piranha_skin.tga") return Detail::None;
        if (std::abs(p.x) > 0.35f) return Detail::Hand;
        if (p.y > 0.65f && p.z > 0.04f) return Detail::Face;
    } else if (name == "Lok" || name == "Lok_prop") {
        if (paint == "loc_eye.tga") return Detail::Eye;
        if (paint != "loc_body.tga") return Detail::None;
        if (std::abs(p.x) > 0.48f) return Detail::Hand;
        if (p.y > 0.85f && p.z > 0.04f) return Detail::Face;
    }
    return Detail::None;
}

struct Surface {
    int normal = -1;
    Detail detail = Detail::None;
    bool Facial() const { return detail == Detail::Face || detail == Detail::Eye; }
};

struct Rounded {
    Shape& shape;
    std::vector<Surface> smooth;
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
                smooth.push_back({int(mid.normal)});
                HalfUV(a.uv[0],b.uv[0],origin,scale);
            }
        }
    }

    // Midpoint on a cubic edge with tangents taken from the two normal
    // planes. Adjacent triangles share it even across texture seams.
    bool Split(Vertex a, Vertex b, Vertex& result, unsigned tex, bool fine)
    {
        if (a.bone != b.bone || smooth[a.point].normal < 0 || smooth[b.point].normal < 0) return false;
        if (a.point > b.point) std::swap(a,b);
        const auto detail = smooth[a.point].detail == smooth[b.point].detail ? smooth[a.point].detail : Detail::None;
        if (fine && (detail == Detail::None || !smooth[a.point].Facial())) return false;
        const unsigned key = (a.point<<16)|b.point;
        auto it = edges.find(key);
        if (it == edges.end()) {
            const Point p = shape.points[a.point], d = shape.points[b.point]-p;
            const Point n = Direction(shape.normals[a.normal]), m = Direction(shape.normals[b.normal]);
            const float length2 = Dot(d,d), turn = Dot(n,m);
            if (!(length2 > 0.000016f && length2 < 0.16f && turn < 0.997f)) return false;
            const float x = Dot(n,d), y = Dot(m,d);
            // The fingers have nearly square sections with smooth normals.
            // Round the convex pads through a quarter turn. The fingers
            // lie side by side along Z with as little as 1 mm between
            // them, so keep the original rule on their facing walls.
            const bool pad = detail == Detail::Hand && length2 < 0.0036f &&
                             x < 0 && y > 0 && std::abs(n.z+m.z) < 1.f;
            const float slope2 = (pad || detail == Detail::Face ? 0.64f : 0.49f)*length2;
            if (!(turn > (pad ? -0.16f : 0.31f)) || x*x > slope2 || y*y > slope2) return false;
            Point offset = (m*y - n*x)*(detail == Detail::Face ? 0.125f : 0.108f);
            if (pad && Dot(offset,offset) > 0.0025f*0.0025f) offset = Unit(offset)*0.0025f;
            if (detail == Detail::Eye) {
                // Circular sagitta in the normal bisector plane. Each eye
                // has its own pivot and painted UVs, even across the back.
                const float cosine = std::sqrt((1+turn)*0.5f);
                offset = Unit(n+m)*((y-x)/(4*(1+cosine)));
            }
            // Spend a second split only on bends visible in close-up.
            const float minimum = detail == Detail::Eye ? 0.0004f : 0.0007f;
            if (Dot(offset,offset) < (fine ? minimum*minimum : 0.000000025f)) return false;
            const Middle mid{unsigned(shape.points.size()),unsigned(shape.normals.size())};
            shape.points.push_back(p+d*0.5f+offset);
            shape.normals.push_back(Quantize(Unit(n+m)));
            smooth.push_back({int(mid.normal),detail});
            it = edges.emplace(key,mid).first;
        }
        result = {a.bone,it->second.point,it->second.normal};
        for (unsigned i = 0; i < tex; ++i) result.uv[i] = HalfUV(a.uv[i],b.uv[i]);
        return true;
    }

    void Face(Triangles& draw, Vertex a, Vertex b, Vertex c, bool fine = false)
    {
        auto same = [](Vertex u, Vertex v) { return u.point == v.point && u.bone == v.bone; };
        if (same(a,b) || same(b,c) || same(a,c)) return;
        Vertex ab{}, bc{}, ca{};
        const bool x = Split(a,b,ab,draw.tex,fine), y = Split(b,c,bc,draw.tex,fine), z = Split(c,a,ca,draw.tex,fine);
        const bool again = !fine && (smooth[a.point].Facial() || smooth[b.point].Facial() || smooth[c.point].Facial());
        auto add = [&](Vertex u, Vertex v, Vertex w) {
            if (again) Face(draw,u,v,w,true);
            else draw.Add(u,v,w);
        };
        if (x && y && z) {
            add(a,ab,ca); add(ab,b,bc); add(bc,c,ca); add(ab,bc,ca);
        } else if (x && y) {
            add(ab,b,bc); add(a,ab,bc); add(a,bc,c);
        } else if (y && z) {
            add(bc,c,ca); add(b,bc,ca); add(b,ca,a);
        } else if (z && x) {
            add(ca,a,ab); add(c,ca,ab); add(c,ab,b);
        } else if (x) { add(a,ab,c); add(ab,b,c); }
        else if (y) { add(b,bc,a); add(bc,c,a); }
        else if (z) { add(c,ca,b); add(ca,a,b); }
        else add(a,b,c);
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
    Rounded rounded{s,std::vector<Surface>(s.points.size())};
    const std::string_view name(m.name, std::find(m.name,m.name+sizeof m.name,'\0')-m.name);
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
                auto& surface = rounded.smooth[v.point];
                if (surface.normal == -1) {
                    surface = {int(v.normal),Feature(name,paint,s.points[v.point])};
                    if (cape) s.points[v.point] = FitCape(s.points[v.point]);
                } else if (surface.normal != int(v.normal)) surface.normal = -2;
                else if (surface.detail != Detail::None && surface.detail != Feature(name,paint,s.points[v.point]))
                    surface.detail = Detail::None;  // leave the join to the inner mouth unchanged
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

// Matrix palette loads in a tooth's display list can also drive the
// surrounding mouth. Save every non-drawing command in its original order.
struct SkinState {
    std::vector<Bytes> commands;
    std::vector<HostBatch> batches;

    bool Read(const Model& m, std::span<const gx_curve::MaterialCount> replaced)
    {
        Layout layout;
        std::vector<unsigned> counts(replaced.size());
        for (auto* b = m.batches; b; b = b->next) {
            auto& state = commands.emplace_back();
            const auto paint = Painting(*b);
            const auto match = std::ranges::find(replaced,paint,&gx_curve::MaterialCount::paint);
            const bool omit = match != replaced.end();
            bool draws = false;
            std::span<const U8> bytes{(const U8*)b+b->hostList,b->hostListSize};
            while (!bytes.empty()) {
                Strip strip;
                if (!layout.Next(bytes,strip)) return false;
                if (omit) state.insert(state.end(),strip.prefix.begin(),strip.prefix.end());
                if (strip.count >= 3) draws = true;
            }
            if (omit) {
                if (!draws) return false;
                ++counts[match-replaced.begin()];
            }
            // A GX_NOP distinguishes an omitted draw from an untouched batch.
            if (omit && state.empty()) state.push_back(0);
            batches.push_back({omit ? state.data() : nullptr,unsigned(state.size())});
        }
        for (size_t i = 0; i < counts.size(); ++i) if (counts[i] != replaced[i].batches) return false;
        return batches.size() == size_t(m.batchCount);
    }
};
std::unordered_map<unsigned,SkinState> sStates;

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

// The two hanging panels have independent chains. Offset only the draw
// matrices, before casting the shadow. The clasp and shoulders stay pinned.
bool gx_curve::HasCape(const Model& m, int count)
{
    if (!sEnabled || count != 134 || m.positionCount != 5562 || m.batchCount != 65 ||
        std::strncmp(m.name,"Tak",sizeof m.name) != 0 || !m.skeleton ||
        m.skeleton->boneCount != count || !m.skeleton->defs) return false;
    const auto* defs = m.skeleton->defs;
    constexpr int chains[]{53,111};
    for (int start : chains) {
        char name[] = "robeb!1";
        if (start == 111) name[4] = 'a';
        for (int i = 0; i < 3; ++i, ++name[6])
            if (std::strncmp(defs[start+i].name,name,sizeof name) != 0) return false;
    }
    return true;
}

void gx_curve::Cape(const Model& m, float* matrices, int count, float time)
{
    if (!HasCape(m,count)) return;
    constexpr int chains[]{53,111};

    // Project the upper spine's up axis onto the root's forward axis.
    // Leaning into a run carries the hem back. Delay the ripple down each
    // panel and let the outer corners catch it at slightly different times.
    const float* spine = matrices + 5*12;
    const float lean = std::clamp(spine[1]*matrices[2] + spine[5]*matrices[6] + spine[9]*matrices[10],0.f,1.f);
    for (int start : chains) for (int i = 0; i < 3; ++i) {
        float* bone = matrices + (start+i)*12;
        const float weight = (i+1)*(i+1)/9.f;
        const float phase = time*4.18879f - 0.62f*i + (start == 111 ? 0.35f : -0.35f);
        const float sway = 0.009f*std::sin(phase);
        const float lift = (0.009f + 0.023f*lean)*(1 + 0.55f*std::sin(2*phase));
        for (int r : {0,4,8}) bone[r+3] += weight*(sway*bone[r] - lift*bone[r+2]);
    }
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

const HostBatch* gx_curve::KeepState(const Model& m, std::span<const MaterialCount> replaced)
{
    if (!sEnabled || !m.content || replaced.empty()) return nullptr;
    auto it = sStates.find(m.content);
    if (it == sStates.end()) {
        if (sStates.size() >= 32) return nullptr;
        it = sStates.try_emplace(m.content).first;
        if (!it->second.Read(m,replaced)) it->second = {};
    }
    return it->second.batches.empty() ? nullptr : it->second.batches.data();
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
    sStates.clear();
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
