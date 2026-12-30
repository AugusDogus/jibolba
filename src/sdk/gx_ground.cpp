// Plant the static triangles of the level. Samples are fixed in the local surface,
// independent of view, frame, draw order and the game's random number generator.
#include "gx_ground.h"
#include "gx_geometry.h"
#include "gx_paint.h"
#include "gx_scenery.h"
#include "game/model.h"
#include "game/texture.h"
#include "game/level.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <tuple>
#include <unordered_map>

namespace gx_ground {
namespace {
using namespace gx_scenery;
using namespace gx_geometry;
Point Unit(Point v) { return v * (1 / std::sqrt(std::max(0.000001f, Dot(v, v)))); }

enum class Habitat { None, Meadow, Moss, Bog, Path, Scree, Ice, Water, Bank, Dream, Rift };
Habitat Soil(std::string_view n)
{
    if (n == "forestground.tga" || n.starts_with("day2_greenground") || n.starts_with("alpgrass") ||
        n == "day2_mossyground.tga" || n == "swampgrasscover.tga") return Habitat::Meadow;
    if (n == "forestclifftop.tga" || n == "day2_mossyrock.tga" || n == "jbground.tga" ||
        n == "plground.tga" || n == "rr2grounda.tga" || n == "rock_grass[stone].tga") return Habitat::Moss;
    if (n == "swampground.tga" || n == "swampground_dark.tga") return Habitat::Bog;
    if (n == "swampbank.tga" || n == "day2_riverbank.tga" || n == "forestriverbank.tga") return Habitat::Bank;
    if (n == "alpsnow.tga" || n == "alpsnowclifftop[stone].tga") return Habitat::Ice;
    if (n == "forestdirt.tga" || n.starts_with("day2_lightground")) return Habitat::Path;
    if (n == "gtground.tga" || n == "gtmound.tga" || n == "gthotground.tga" ||
        n == "alpground.tga" || n == "rockground[dirt].tga") return Habitat::Scree;
    if (n == "rr1rvrwtra.tga" || n == "swampmuck.tga" || n == "fallswatera.tga") return Habitat::Water;
    if (n == "darkblue_bobbles.tga" || n == "dream_ground.tga" || n == "poppies.tga") return Habitat::Dream;
    if (n == "nightmarerocky.tga" || n == "nmtumorsquish.tga") return Habitat::Rift;
    return Habitat::None;
}

float Density(Habitat soil)
{
    switch (soil) {
        case Habitat::Meadow: return 3.7f;
        case Habitat::Moss: return 1.4f;
        case Habitat::Bog: return 0.93f;
        case Habitat::Bank: return 0.65f;
        case Habitat::Water: return 0.044f;
        case Habitat::Ice: return 0.095f;
        case Habitat::Scree: return 0.31f;
        case Habitat::Path: return 0.30f;
        case Habitat::Dream: return 0.43f;
        case Habitat::Rift: return 0.15f;
        case Habitat::None: return 0;
    }
    return 0;
}

struct Random {
    uint32_t state;
    float Next()
    {
        state = state * 1664525u + 1013904223u;
        return float(state >> 8) / 16777216;
    }
};

struct Seed {
    const Mesh* mesh;
    Point p, up;
    float scale, angle, light, wind;
};
struct Patch {
    Point center;
    std::vector<Seed> seeds;
};
struct Ground {
    std::vector<Patch> patches;
    Matrix transform;
};
std::unordered_map<unsigned, Ground> sGround;
std::vector<const Ground*> sVisible;
std::vector<Point> sHosts;
int sLevel = -1;
size_t sSeeds;
constexpr size_t kMaxSeeds = 300000;

struct Plant { const Mesh* mesh; float size, wind; };
Plant Choose(Habitat soil, float pick)
{
    if (soil == Habitat::Dream) {
        if (pick < 0.16f) return {Find("dream_coral"), 0.74f, 0.012f};
        if (pick < 0.4f) return {Find("dream_caps"), 0.79f, 0.017f};
        return {Find("dream_fern"), 0.72f, 0.025f};
    }
    if (soil == Habitat::Rift) {
        if (pick < 0.15f) return {Find("crystal_cluster"), 0.62f, 0};
        if (pick < 0.54f) return {Find("dream_caps"), 0.78f, 0.012f};
        return {Find("dream_coral"), 0.71f, 0.015f};
    }
    if (soil == Habitat::Ice) {
        if (pick < 0.27f) return {Find("alpine_sprig"), 0.87f, 0.017f};
        return {Find("frost"), 0.75f, 0};
    }
    if (soil == Habitat::Scree) {
        if (pick < 0.14f) return {Find("succulent"), 0.86f, 0.005f};
        if (pick < 0.58f) return {Find("dry_tuft"), 0.98f, 0.025f};
        return {Find("pebbles"), 0.67f, 0};
    }
    if (soil == Habitat::Path) return {Find(pick < 0.55f ? "leaf_litter" : "pebbles"), 0.79f, 0};
    if (soil == Habitat::Water) return {Find(pick < 0.78f ? "lily_pad" : "lily_bloom"), 1.3f, 0.006f};
    if (soil == Habitat::Bank) return {Find(pick < 0.74f ? "reeds" : "iris"), 0.98f, 0.08f};
    if (soil == Habitat::Bog && pick < 0.064f) return {Find("bog_fungi"), 0.85f, 0.006f};
    if (pick < 0.014f) return {Find("toadstools"), 0.86f, 0.002f};
    if (pick < 0.03f && (sLevel == LEVEL_ST1D1 || sLevel == LEVEL_ST1D2 || sLevel == LEVEL_INTRO))
        return {Find("jungle_orchid"), 0.82f, 0.029f};
    if (pick < 0.080f) return {Find(soil == Habitat::Bog ? "iris" : "wildflowers"), 0.82f, 0.022f};
    if (pick < 0.14f) return {Find("fern"), 0.77f, 0.027f};
    if (pick < 0.30f) return {Find("sprouts"), 0.91f, 0.025f};
    return {Find("grass"), 0.80f, 0.039f};
}

void PlantTriangle(Ground& land, std::unordered_map<uint64_t, size_t>& cells, Habitat soil, Corner a, Corner b, Corner c)
{
    const Point ab = b.p - a.p, ac = c.p - a.p;
    Point up = Cross(ab, ac);
    const float area2 = std::sqrt(Dot(up, up));
    if (!(area2 > 0.002f && area2 < 10000.f)) return;
    if (up.y < area2 * (soil == Habitat::Water ? 0.9999f : 0.72f)) return;
    up = up * (1 / area2);
    // Keep the flat fighting area clear. The decorative crystals are
    // clustered along the sloping rim, away from the collectable shards.
    if (soil == Habitat::Rift && up.y > 0.986f) return;

    // The two materials at the edge of a path can meet on one triangle.
    // A few small stones there, with the taller stems on the grass.
    auto bits = [](float x) { return std::bit_cast<uint32_t>(x); };
    Random r{bits(a.p.x) ^ (bits(b.p.z) * 0x7f4a7c15u) ^ (bits(c.p.y) * 0x9e3779b9u)};
    const int count = std::min(192, int(0.5f * area2 * Density(soil) + r.Next()));
    for (int i = 0; i < count && sSeeds < kMaxSeeds; ++i) {
        float u = r.Next(), v = r.Next();
        if (u + v > 1) { u = 1-u; v = 1-v; }
        const float visible = a.coverage * (1-u-v) + b.coverage * u + c.coverage * v;
        if (visible < 0.5f || visible < r.Next()) continue;
        const Point p = a.p + ab * u + ac * v;
        if (!(std::abs(p.x) < 100000 && std::abs(p.z) < 100000 && std::abs(p.y) < 100000)) continue;
        const float patch = std::sin(p.x * 1.6f + p.z * 0.7f) + std::sin(p.z * 1.72f - p.x * 0.31f) +
                            0.6f * std::sin(p.z * 3.12f + p.x * 2.6f);
        if (patch < -0.65f && r.Next() > 0.14f) continue;
        const Plant plant = Choose(soil, r.Next());
        if (!plant.mesh) continue;
        const float light = a.light * (1-u-v) + b.light * u + c.light * v;
        const float scale = plant.size * (0.60f + r.Next() * 0.65f) * (1 + patch * 0.08f);
        const bool luminous = soil == Habitat::Dream || soil == Habitat::Rift;
        const float tint = (luminous ? 1.12f : 0.52f + std::min(0.44f, light * 0.5f)) * (0.87f + 0.17f * r.Next());
        const int x = int(std::floor(p.x/6)), z = int(std::floor(p.z/6));
        const uint64_t key = (uint64_t(uint32_t(x)) << 32) | uint32_t(z);
        const auto [at, added] = cells.emplace(key, land.patches.size());
        if (added) land.patches.push_back({{float(6*x + 3), 0, float(6*z + 3)}, {}});
        land.patches[at->second].seeds.push_back({plant.mesh, p, up, scale, r.Next() * 6.2831853f, tint, plant.wind});
        ++sSeeds;
    }
}

void Sow(Ground& land, const Model& m, const float* world)
{
    std::copy_n(world, 16, land.transform.begin());
    std::unordered_map<uint64_t, size_t> cells;
    for (auto* b = m.batches; b; b = b->next) {
        if (!b->hostVertices || !b->material || !b->material->count || b->hostCount < 3) continue;
        const auto soil = Soil(gx_paint::Name(b->material->stages[0].texture));
        if (soil == Habitat::None) continue;
        if (soil == Habitat::Water && sLevel != LEVEL_ST1D1 && sLevel != LEVEL_INTRO && sLevel != LEVEL_ST1D3) continue;
        const auto* v = (const uint8_t*)b + b->hostVertices;
        Corner a = Read(m, *b, v, world), next = Read(m, *b, v+b->hostStride, world);
        for (unsigned k = 2; k < b->hostCount; ++k) {
            const Corner c = Read(m, *b, v + k * b->hostStride, world);
            // A strip reverses its winding at every step, also across the joins.
            if (k % 2) PlantTriangle(land, cells, soil, next, a, c);
            else PlantTriangle(land, cells, soil, a, next, c);
            a = next;
            next = c;
        }
    }
}

Matrix At(const Mesh& mesh, Point p, Point up, float scale, float angle)
{
    const Point side = Unit(Cross(up, {std::sin(angle), 0, std::cos(angle)}));
    const Point across = Cross(side, up);
    const Point x = side * scale, y = up * scale, z = across * scale;
    const float* b = mesh.bounds;
    const Point base = p + x * b[0] + y * b[1] + z * b[2];
    return {x.x*b[3], x.y*b[3], x.z*b[3], 0, y.x*b[4], y.y*b[4], y.z*b[4], 0,
            z.x*b[5], z.y*b[5], z.z*b[5], 0, base.x, base.y, base.z, 1};
}

// Follow a looping path over a particular flower. The bank and heading follow
// its tangent. Only the hinge of each wing is animated on the graphics card.
Matrix Flight(const Mesh& mesh, const Seed& s, float time, float size)
{
    const float t = (1.11f + 0.46f*s.angle)*time + 31*s.angle;
    const float rise = 0.64f + 0.18f*std::sin(t*2) + 0.08f*std::sin(5*t);
    const Point p = s.p + Point{0.56f*std::cos(t), rise, 0.37f*std::sin(t*2)};
    const float yaw = std::atan2(0.56f*std::sin(t), -0.74f*std::cos(t*2));
    return At(mesh, p, Unit({0.29f*std::cos(t), 1, 0.24f*std::sin(2*t)}), size, yaw);
}

// Pick the same host for each six-metre patch before view culling.
const Seed& Host(const Patch& patch)
{
    const auto& seeds = patch.seeds;
    const auto host = std::find_if(seeds.begin(), seeds.end(), [](const Seed& seed) {
        const auto name = seed.mesh->name;
        return name == "reeds" || name == "iris" || name == "bog_fungi" || name == "lily_bloom";
    });
    return host == seeds.end() ? seeds.front() : *host;
}

void Butterfly(Batch& batch, const Seed& seed, float distance)
{
    if (seed.angle > 1.14f || distance < 1.4f || distance > 19 ||
        (seed.mesh->name != "wildflowers" && seed.mesh->name != "iris" && seed.mesh->name != "jungle_orchid")) return;
    const auto* mesh = Find(sLevel == LEVEL_ST1D3 ? "butterfly_moon" :
                            seed.angle < 0.57f ? "butterfly_ember" : "butterfly_azure");
    if (!mesh) return;
    const float size = std::clamp(std::min((distance-1.4f)/1.5f, (19-distance)/5), 0.f, 1.f);
    batch.models.push_back({mesh, Flight(*mesh, seed, batch.world.time, size),
                            Flight(*mesh, seed, batch.world.time - 1.f/60, size), 1, 0, 0.64f, 1, Surface::Butterfly});
}
}

void Clear()
{
    sVisible.clear();
    sHosts.clear();
    sGround.clear();
    sLevel = -1;
    sSeeds = 0;
}

void Begin(int level)
{
    sVisible.clear();
    sHosts.clear();
    if (level != sLevel) {
        Clear();
        sLevel = level;
    }
}

void Collect(const Model& m, const float* world)
{
    if (!m.content || m.positionCount < 12 || !(m.flags & kModelColors)) return;
    // The high shelves at the swamp entrance share their model but have
    // different rotations and scales. Meet over the outer lip of each cap,
    // clear of the middle of the landing. Never plant grass on the steps.
    if (sLevel == LEVEL_ST1D3 && (m.positionCount == 150 || m.positionCount == 79) &&
        m.batches && m.batches->material && m.batches->material->count &&
        gx_paint::Name(m.batches->material->stages[0].texture) == "tv_mushroombig.tga") {
        const auto& hi = m.box.hi;
        sHosts.push_back(Transform({-0.62f*hi.x,hi.y,0.36f*hi.z},world));
        return;
    }
    // The dream islands are individually placed and scaled. Only use a
    // patch while the surface is at the exact transform it was planted on.
    const bool islands = sLevel == LEVEL_ST1N2 || sLevel == LEVEL_ST1N3 || sLevel == LEVEL_ST1N4 ||
                         sLevel == LEVEL_ST2RWA || sLevel == LEVEL_ST2RWB || sLevel == LEVEL_ST2RWC;
    if (!islands && (world[0] != 1 || world[5] != 1 || world[10] != 1 || world[1] ||
                     world[2] || world[4] || world[6] || world[8] || world[9])) return;
    auto [it, inserted] = sGround.try_emplace(m.content);
    auto& land = it->second;
    if (inserted) Sow(land, m, world);
    if (!land.patches.empty() && std::equal(world, world+16, land.transform.begin())) sVisible.push_back(&land);
}

void Gather(Batch& batch, const float* proj)
{
    const float* camera = batch.world.camera.data();
    const Point eye = {-camera[0]*camera[12] - camera[1]*camera[13] - camera[2]*camera[14], 0,
                       -camera[8]*camera[12] - camera[9]*camera[13] - camera[10]*camera[14]};
    struct Group { const Patch* patch; float distance; };
    static std::vector<Group> groups;
    groups.clear();
    for (const Ground* land : sVisible) for (const Patch& patch : land->patches) {
        const Point to = patch.center - eye;
        if (Dot(to, to) < 33*33) groups.push_back({&patch, Dot(to, to)});
    }
    sVisible.clear();
    std::sort(groups.begin(), groups.end(), [](Group a, Group b) { return a.distance < b.distance; });
    const size_t capacity = batch.models.size() + 2800;
    auto& air = batch.world.air;
    size_t colonies = 0;
    auto gather = [&](Point p, float phase) {
        const Point v = Transform(p,camera);
        if (Dot(v,v) >= 15*15 || v.z > 2 || std::abs(proj[0]*v.x + proj[1]*v.z) > 3 - v.z ||
            std::abs(proj[2]*v.y + proj[3]*v.z) > 4 - v.z) return;
        air.colonies[colonies++] = {p.x,p.y,p.z,1 + phase};
    };
    if (air.kind == Air::Fireflies) {
        // Frogger has clumps of dream rosettes. Use the same flower for
        // each group even when the two views submit them in reverse order.
        for (const Placement& model : batch.models) {
            if (model.mesh->name == "dream_rosette" || model.mesh->name == "meadow_tuft")
                sHosts.push_back(Transform({0.5f,1,0.5f},model.world.data()));
        }
        std::sort(sHosts.begin(), sHosts.end(), [](Point a, Point b) {
            return std::tie(a.x,a.y,a.z) < std::tie(b.x,b.y,b.z);
        });
        for (Point p : sHosts) {
            if (colonies == air.colonies.size()) break;
            const auto near = [p](const gx_sun::Row& host) {
                const Point delta = p - Point{host[0],host[1],host[2]};
                return Dot(delta,delta) < 2*2;
            };
            if (std::none_of(air.colonies.begin(), air.colonies.begin()+colonies, near)) gather(p, 0);
        }
    }
    sHosts.clear();
    for (const auto& group : groups) {
        if (air.kind == Air::Fireflies && group.distance < 20*20 && colonies < air.colonies.size()) {
            const Seed& seed = Host(*group.patch);
            const float* b = seed.mesh->bounds;
            gather(seed.p + seed.up * ((b[1] + b[4]) * seed.scale), seed.angle);
        }
        for (const auto& seed : group.patch->seeds) {
            if (batch.models.size() >= capacity) return;
            const Point v = Transform(seed.p, camera);
            if (v.z > 1 || Dot(v,v) >= 28*28 || std::abs(proj[0]*v.x + proj[1]*v.z) > 2 - v.z ||
                std::abs(proj[2]*v.y + proj[3]*v.z) > 3 - v.z) continue;
            const float d = std::sqrt(Dot(v,v));
            const float fade = std::min((28 - d)/10, 1.f);
            const auto m = At(*seed.mesh, seed.p, seed.up, seed.scale * fade, seed.angle);
            const bool glow = seed.mesh->name.starts_with("dream_") || seed.mesh->name == "crystal_cluster";
            batch.models.push_back({seed.mesh, m, m, 1, seed.wind * seed.scale * fade, glow ? 0.55f : 0.f, seed.light});
            Butterfly(batch, seed, d);
        }
    }
}
}
