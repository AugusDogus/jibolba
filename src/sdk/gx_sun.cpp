// Trace against the fixed set of cliffs, trees and buildings, including those
// outside the view. Parallel light makes a two-dimensional grid sufficient:
// all points on the ray (x,y,z) + t*(sx,1,sz) have the same (x-sx*y,z-sz*y).
#include "gx_sun.h"
#include "gx_geometry.h"
#include "gx_slopes.h"
#include "gx_banks.h"
#include "gx_paint.h"
#include "gx_finish.h"
#include "game/level.h"
#include "game/scene.h"
#include "game/texture.h"
#include <algorithm>
#include <cmath>

namespace gx_sun {
Light ForLevel(int level)
{
    switch (level) {
        case LEVEL_ST1D1: case LEVEL_ST1D2: case LEVEL_ST1RR1: case LEVEL_ST1RR2:
        case LEVEL_INTRO: case LEVEL_D_VINE: case LEVEL_D_FRENZY:
            return {-0.78f, 0.53f, 1.0f, 0.85f, 1.0f, 0.85f, 0.53f, 0};
        case LEVEL_ST1D3: case LEVEL_D_ARENA: case LEVEL_D_FROGGER:
            return {0.63f, 0.40f, 0.84f, 1.18f, 0.86f, 1.0f, 0.45f, 0};
        case LEVEL_ST2RAA: case LEVEL_D_SNOW: case LEVEL_D_SNOWTRICK:
            return {-0.92f, 0.33f, 0.79f, 0.73f, 0.65f, 0.80f, 1.0f, 0};
        case LEVEL_ST2RAB: case LEVEL_PLNTRM1A: case LEVEL_ANMLTMPL: case LEVEL_ANMLPZZL:
            return {0.48f, -0.79f, 0.91f, 0.72f, 1.0f, 0.69f, 0.39f, 0};
        case LEVEL_ST1N1: case LEVEL_ST1N2: case LEVEL_ST1N3: case LEVEL_ST1N4: case LEVEL_DRMTWR:
            return {0.49f, -0.41f, 0.0f, 0.41f, 0.42f, 0.78f, 1.0f, level == LEVEL_ST1N1 ? 1.f : 0.47f};
        case LEVEL_DRMFORT: case LEVEL_FINAL:
            return {0.49f, -0.41f, 0.0f, 0.41f, 0.42f, 0.78f, 1.0f, 0};
        case LEVEL_ST2RWA: case LEVEL_ST2RWB: case LEVEL_ST2RWC: case LEVEL_ST2RR3:
        case LEVEL_PLNTRM1B: case LEVEL_ST2MJINT:
            return {-0.57f, 0.27f, 0.45f, 0.58f, 0.97f, 0.67f, 1.0f, 0};
        default:
            return {-0.60f, 0.40f, 0.6f, 0.42f, 1.0f, 0.89f, 0.64f, 0};
    }
}

namespace {
using namespace gx_geometry;
struct Face {
    Row start, inverse, rise;
    float x0, z0, x1, z1;
};
// In the projected face, a positive kind transmits sunlight. A negative
// kind is also the brush for the second, world-scaled surface pass.
enum class Cover { Leaf = 1, Bare = 0, Moss = -1, Stone = -2, Soil = -3, Ice = -4 };
constexpr size_t kMaxFaces = 250000, kMaxLinks = 2000000;

void Add(std::vector<Face>& faces, Point a, Point b, Point c, Cover cover)
{
    const Point u = b - a, v = c - a;
    const float det = u.x*v.z - u.z*v.x;
    if (!(std::abs(det) > 0.001f) || faces.size() == kMaxFaces) return;
    const float x0 = std::min({a.x,b.x,c.x}), x1 = std::max({a.x,b.x,c.x});
    const float z0 = std::min({a.z,b.z,c.z}), z1 = std::max({a.z,b.z,c.z});
    if (!(x1-x0 < 64 && z1-z0 < 64 && x0 >= -16000 && z0 >= -16000 && x1 < 16000 && z1 < 16000)) return;
    // (u,v) coordinates of a ray's intersection come from the inverse
    // of the two projected sides. Depth follows by linear interpolation.
    faces.push_back({{a.x,a.z,a.y,float(cover)}, {v.z/det,-v.x/det,-u.z/det,u.x/det},
                     {u.y,v.y,0,0}, x0,z0,x1,z1});
}

void Cast(std::vector<Face>& faces, const Instance& instance, const Light& light)
{
    if (instance.flags & (kInstanceHidden | kInstanceSky | kInstanceBillboard | kInstanceBillboardY) ||
        instance.state & (kInstanceAdditive | kInstanceEffect) || instance.radius < 0.45f ||
        (instance.info && instance.info->actor)) return;
    const Model* m = instance.GetModel(0);
    if (!m || !m->content || m->flags & kModelSkinned || !m->positions || m->positionCount < 8) return;
    struct Patch { size_t face; Slopes::Corners ids; Point normal; };
    std::vector<Patch> patches;
    const auto* bank = gx_banks::Get(*m);
    Slopes slopes(bank ? unsigned(bank->points.size()) : std::min(m->positionCount,65536));
    const float* matrix = &instance.mtx.m[0][0];
    struct Vertex { unsigned id; Point world, ray; };
    auto project = [&](unsigned id, Point q) {
        return Vertex{id,q,{q.x - q.y*light.x, q.y, q.z - q.y*light.z}};
    };
    unsigned batch = 0;
    for (auto* b = m->batches; b; b = b->next, ++batch) {
        if (!b->hostVertices || !b->material || !b->material->count || b->hostCount < 3) continue;
        const auto name = gx_paint::Name(b->material->stages[0].texture);
        using gx_finish::Surface;
        const Surface kind = gx_finish::Classify(name);
        const bool leaves = kind == Surface::Leaves || name.starts_with("bigpine_mainbranch");
        if (!leaves && kind != Surface::Earth && kind != Surface::Grass && kind != Surface::Snow &&
            kind != Surface::Stone && kind != Surface::Wood && !name.starts_with("bigpine_bark")) continue;
        if (name.find("blade") != name.npos || name.find("foreground") != name.npos) continue;
        const auto cover = leaves ? Cover::Leaf : kind == Surface::Grass ? Cover::Moss :
                           kind == Surface::Stone ? Cover::Stone : kind == Surface::Snow ? Cover::Ice :
                           kind == Surface::Earth ? Cover::Soil : Cover::Bare;
        const auto triangle = [&](Vertex a, Vertex next, Vertex c) {
            const size_t face = faces.size();
            Add(faces, a.ray, next.ray, c.ray, cover);
            if (cover < Cover::Bare && faces.size() > face) {
                const Slopes::Corners ids{a.id,next.id,c.id};
                patches.push_back({face,ids,slopes.Add(ids,a.world,next.world,c.world)});
            }
        };
        if (bank && bank->lists[batch].list) {
            auto point = [&](unsigned id) { return project(id,Transform(bank->points[id],matrix)); };
            for (const auto& ids : bank->patches[batch].triangles) triangle(point(ids[0]),point(ids[1]),point(ids[2]));
            continue;
        }
        const auto vertex = [&](unsigned i) {
            const U8* p = (const U8*)b + b->hostVertices + i*b->hostStride;
            return project(Index(p,b->hostFormat & 3),Position(*m,p,b->hostFormat & 3,matrix));
        };
        auto a = vertex(0), next = vertex(1);
        for (unsigned i = 2; i < b->hostCount; ++i) {
            const auto c = vertex(i);
            if (i%2) triangle(next,a,c);
            else triangle(a,next,c);
            a = next;
            next = c;
        }
    }
    for (const auto& patch : patches) {
        auto& rise = faces[patch.face].rise;
        const auto uv = slopes.Pack(patch.ids,patch.normal);
        rise[2] = uv[0];
        rise[3] = uv[1];
    }
}

void Walk(std::vector<Face>& faces, const SceneNode& node, const Light& light)
{
    if (node.Kind() == kSceneNode_Instance && node.instance) Cast(faces, *node.instance, light);
    for (auto* child = node.child; child; child = child->next) Walk(faces, *child, light);
}

// Three dense arrays for WebGPU. A cell contains a range of links, and
// each link is the index of a face that can intersect a ray through it.
Map Partition(const std::vector<Face>& faces)
{
    if (faces.empty()) return {};
    float x0 = faces[0].x0, z0 = faces[0].z0, x1 = faces[0].x1, z1 = faces[0].z1;
    for (const Face& f : faces) {
        x0 = std::min(x0, f.x0); z0 = std::min(z0, f.z0);
        x1 = std::max(x1, f.x1); z1 = std::max(z1, f.z1);
    }
    // Wide faces in the shrine can fill millions of cells. A coarser
    // acceleration grid uses fewer links without changing the rays.
    float scale = std::min(1.f, 511.f / std::max(x1-x0, z1-z0));
    for (;;) {
        size_t links = 0;
        for (const Face& f : faces) {
            const int columns = 1 + int((f.x1-x0)*scale) - int((f.x0-x0)*scale);
            const int rows = 1 + int((f.z1-z0)*scale) - int((f.z0-z0)*scale);
            links += columns * rows;
            if (links > kMaxLinks) break;
        }
        if (links <= kMaxLinks) break;
        scale *= 0.75f;
    }
    const int width = 1+int((x1-x0)*scale), height = 1+int((z1-z0)*scale);
    auto grid = std::make_shared<Grid>();
    grid->origin = {x0,z0,scale,0};
    grid->size = {float(width),float(height),0,0};
    grid->cells.resize(width*height);
    auto each = [&](const Face& f, auto visit) {
        const int right = int((f.x1-x0)*scale), bottom = int((f.z1-z0)*scale);
        for (int z = int((f.z0-z0)*scale); z <= bottom; ++z)
            for (int x = int((f.x0-x0)*scale); x <= right; ++x) visit(grid->cells[z*width + x]);
    };
    for (const Face& f : faces) each(f, [](Grid::Cell& cell) { ++cell.count; });
    uint32_t total = 0;
    for (auto& cell : grid->cells) {
        cell.first = total;
        total += cell.count;
        cell.count = 0;
    }
    grid->links.resize(total);
    grid->triangles.reserve(faces.size());
    for (const Face& f : faces) {
        each(f, [&](Grid::Cell& cell) {
            grid->links[cell.first + cell.count++] = uint32_t(grid->triangles.size());
        });
        grid->triangles.push_back({f.start,f.inverse,f.rise});
    }
    return grid;
}

int sLevel = -1;
unsigned sScene;
Map sMap;
}

Map Collect(int level, unsigned scene, const SceneNode* tree, const Light& light)
{
    // Two players have different handles for the same landscape. The first
    // scene during loading is often empty, so try again for the next one.
    if (level == sLevel && (sMap || sScene == scene)) return sMap;
    sLevel = level;
    sScene = scene;
    sMap.reset();
    if (light.sunlight <= 0 || !tree) return {};
    std::vector<Face> faces;
    Walk(faces, *tree, light);
    sMap = Partition(faces);
    return sMap;
}

void Clear()
{
    sMap.reset();
    sLevel = -1;
}
}
