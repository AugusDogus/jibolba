// Mesh selection for the host. The game still owns visibility, pickups, collision, LOD and animation.
#include "gx_scenery.h"
#include "gx_main.h"
#include "gx_paint.h"
#include "game/model.h"
#include "gx_ground.h"
#include "gx_geometry.h"
#include "gx_banks.h"
#include "game/level.h"
#include "game/texture.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string_view>

namespace gx_scenery {
namespace {
Batch sBatch;

Air Weather(int level)
{
    switch (level) {
        case LEVEL_ST1D1: case LEVEL_ST1D2: case LEVEL_ST1RR1: case LEVEL_ST1RR2:
        case LEVEL_INTRO: case LEVEL_D_VINE: case LEVEL_D_FRENZY: return {Air::Pollen, 670};
        case LEVEL_ST1D3: case LEVEL_D_ARENA: case LEVEL_D_FROGGER: return {Air::Fireflies, 420};
        case LEVEL_ST2RAA: case LEVEL_D_SNOW: case LEVEL_D_SNOWTRICK: return {Air::Snow, 3400};
        case LEVEL_ST2RAB: case LEVEL_ANMLPZZL: return {Air::Embers, 380};
        case LEVEL_ST1N1: case LEVEL_ST1N2: case LEVEL_ST1N3: case LEVEL_ST1N4:
        case LEVEL_DRMTWR: case LEVEL_ST2RWA: case LEVEL_ST2RWB: case LEVEL_ST2RWC:
        case LEVEL_ST2RR3: case LEVEL_DRMFORT: case LEVEL_FINAL: return {Air::Starlight, 640};
        default: return {};
    }
}

std::string_view Name(const char (&name)[32])
{
    return {name, size_t(std::find(name, name + 32, '\0') - name)};
}

// A few artists' names were reused for different items. The material or size then distinguishes them.
const Mesh* Replacement(const Model& m, const float* world)
{
    const auto n = Name(m.name);
    const Material* material = m.batches ? m.batches->material : nullptr;
    const auto paint = material && material->count ? gx_paint::Name(material->stages[0].texture) : std::string_view{};
    if (n == "feather5Shape") return Find("plume_ember");
    if (n == "FeatherBlueShape") return Find("plume_blue");
    if (n == "FeatherPurpleShape") return Find("plume_violet");
    if (n == "FeatherYellShape") return Find("plume_gold");
    if (n == "acornShape" || (n == "polySurfaceShape1" && paint == "acorn_a.tga")) return Find("acorn");
    if (n == "purple_berryShape" || (n == "ALCMY_V_Purple_Berry" && paint == "purple_berry.tga")) return Find("berry_purple");
    if ((n == "polySurfaceShape10" || n == "ALCMY_V_blue_berry") && paint == "blue_berry.tga") return Find("berry_blue");
    if (n == "MelonShape") return Find("melon");
    if (n == "Red_MelonShape" || (n == "ALCMY_V_red_melon" && m.positionCount == 62)) return Find("melon_red");
    if (n == "Green_PearShape" || (n == "ALCMY_V_green_pear" && m.positionCount == 50)) return Find("pear");
    if (n == "yellow_squashShape" || n == "ALCMY_V_yellow_squash") return Find("squash");
    if (n.starts_with("pineCone") || n.find("pinecone") != n.npos) {
        if (paint == "red_pinecone.tga") return Find("cone_red");
        if (paint == "blue_pinecone.tga") return Find("cone_blue");
        if (paint == "purple_pinecone.tga") return Find("cone_purple");
        if (paint == "green_pinecone.tga") return Find("cone_green");
        if (paint == "yellow_pinecone.tga") return Find("cone_yellow");
    }
    if (n == "SpawnBallRedShape") return Find("orb_red");
    if (n == "SpawnBallGreenShape") return Find("orb_green");
    if (n == "SpawnBallBlueShape") return Find("orb_blue");
    if (n == "SpawnBallPurpleShape") return Find("orb_purple");
    if (n == "SpawnBallYellowShape") return Find("orb_yellow");
    if (n == "ACLMY_ScrollShape") return Find("scroll");
    if (n == "woodykey") return Find("key");
    if (n == "tiki" && m.positionCount == 258) return Find(m.box.hi.y > 1.f ? "totem_grand" : "totem");
    if (n == "Dream_manaShape") return Find("dream_mana");
    if (n == "mini_dream_manaShape") return Find("dream_mana_mini");
    if (n == "dinkypickup_goodShape") return Find("dinky_good");
    if (n == "dinkypickup_badShape") return Find("dinky_bad");
    if (n == "ALCHMY_Crystal10Shape") return Find("amethyst");
    if (m.positionCount == 73 && n == "geode_blueShape") return Find("geode_blue");
    if (m.positionCount == 73 && n.starts_with("geode_purple")) return Find("geode_purple");
    if (m.positionCount == 66 && n.find("_crystal_spnr") != n.npos) {
        if (paint == "crystalspawnerred.tga") return Find("vein_red");
        if (paint == "crystalspawneryellow.tga") return Find("vein_yellow");
        if (paint == "crystalspawnergreen.tga") return Find("vein_green");
    }
    if (n == "ShardShape") {
        if (paint == "crystal_shard_red.tga") return Find("shard_red");
        if (paint == "crystal_shard_yellow.tga") return Find("shard_yellow");
        if (paint == "crystal_shard_green.tga") return Find("shard_green");
        if (paint == "crystal_shard_blue.tga") return Find("shard_blue");
        if (paint == "crystal_shard_purple.tga" || paint == "crystala.tga") return Find("shard_purple");
    }
    if (n == "brk_woody_tower7Shape" && m.positionCount == 333) return Find("lookout");
    if (n.starts_with("big_pine") && m.positionCount >= 800) {
        if (paint.find("_snw") == paint.npos) return Find("pine");
        // Stable across views and independent of the game's random stream.
        const uint32_t x = uint32_t(std::lround(world[12]*2)), z = uint32_t(std::lround(world[14]*2));
        const unsigned crown = ((x * 0x9e3779b1u) ^ (z * 0x85ebca77u)) >> 30;
        return Find(crown == 0 ? "pine_snow_lean" : crown == 1 ? "pine_snow_full" : "pine_snow");
    }
    if (n.starts_with("Rock_LargeShape") && m.positionCount == 67) return Find("boulder_large");
    if (n.starts_with("Rock_MediumShape") && m.positionCount == 48) return Find("boulder_medium");
    if (n.starts_with("Rock_SmallShape") && m.positionCount == 30) return Find("boulder_small");
    if (paint == "dreamplant.tga" && m.positionCount == 143) return Find("dream_rosette");
    if (n.starts_with("GrassClump_") && (m.positionCount == 82 || m.positionCount == 105)) return Find("meadow_tuft");
    if (n == "FlowersShape" && m.positionCount == 162) return Find("alpine_flowers");
    if (m.positionCount == 296 && paint == "grassblade.tga") return Find(m.box.hi.y > 1.4f ? "jungle_bush" : "jungle_bush_alt");
    if (m.positionCount == 292 && paint == "shrub01leavs.tga") return Find(m.box.hi.y > 1.f ? "jungle_bloom" : "jungle_bloom_alt");
    return nullptr;
}

// The mesh's packed positions are in the unit cube. Fit it to the actual local box
// before the instance matrix, so animated rotations and non-uniform scale stay intact.
Matrix Fit(const Mesh& mesh, const Aabb& box, const float* m)
{
    Matrix result = {};
    float lo[] = {box.lo.x, box.lo.y, box.lo.z};
    float hi[] = {box.hi.x, box.hi.y, box.hi.z};
    if (mesh.name.starts_with("pine")) {
        // The trunk grows at (0,0), off centre in the crown's box.
        for (int i : {0, 2}) {
            const float scale = 0.86f * (hi[i] - lo[i]) / mesh.bounds[3+i];
            lo[i] = scale * mesh.bounds[i];
            hi[i] = lo[i] + scale * mesh.bounds[3+i];
        }
    }
    for (int j = 0; j < 3; ++j) {
        result[12 + j] = m[12 + j];
        for (int i = 0; i < 3; ++i) {
            result[4 * i + j] = (hi[i] - lo[i]) * m[4 * i + j];
            result[12 + j] += lo[i] * m[4 * i + j];
        }
    }
    result[15] = 1;
    return result;
}

std::array<float,3> Tint(std::string_view id)
{
    if (id.ends_with("_blue") || id == "dinky_bad") return {0.09f,0.61f,1};
    if (id.ends_with("_green") || id == "dinky_good") return {0.38f,1,0.16f};
    if (id.ends_with("_red")) return {1,0.12f,0.055f};
    if (id.ends_with("_violet") || id.ends_with("_purple") || id == "amethyst") return {0.72f,0.19f,1};
    if (id == "plume_ember") return {1,0.47f,0.067f};
    return {1,0.78f,0.14f};
}
}

// An emitter follows the same rotation, nonuniform scale and interpolated
// pose as the mesh. The quads only cover the immediate neighbourhood.
unsigned Batch::Lights(bool halfway, std::span<Light> out) const
{
    using namespace gx_geometry;
    unsigned n = 0;
    for (const Placement& model : models) {
        if (n == out.size()) break;
        if (model.glow < 1) continue;
        const auto& m = halfway ? model.half : model.world;
        const auto& camera = halfway ? world.halfCamera : world.camera;
        const Point p = Transform(Transform({0.5f,0.55f,0.5f},m.data()),camera.data());
        if (!(p.z < -0.45f && p.z > -32)) continue;
        const float height = std::sqrt(m[4]*m[4] + m[5]*m[5] + m[6]*m[6]);
        const float radius = std::clamp(0.59f + height,0.64f,2.1f);
        const auto name = model.mesh->name;
        const float intensity = name.starts_with("plume_") ? 0.88f : name.starts_with("vein_") ? 0.54f : 1;
        out[n++] = {p.x,p.y,p.z,radius,Tint(name),intensity*model.alpha};
    }
    return n;
}

void Begin(int level, unsigned frame, const float* camera, const Matrix& halfCamera, const SceneNode* tree, unsigned scene)
{
    sBatch.models.clear();
    sBatch.water.vertices.clear();
    sBatch.water.strips.clear();
    sBatch.shadow = {};
    sBatch.world = {};
    sBatch.world.level = gx_main::CurrentLook().remaster ? level : -1;
    gx_curve::Begin(frame, sBatch.world.level >= 0);
    if (sBatch.world.level < 0) return;
    const auto light = gx_sun::ForLevel(level);
    sBatch.world.light = light;
    sBatch.world.air = Weather(level);
    sBatch.world.map = gx_sun::Collect(level, scene, tree, light);
    gx_ground::Begin(level);
    std::copy_n(camera, 16, sBatch.world.camera.begin());
    sBatch.world.halfCamera = halfCamera;
    sBatch.world.time = float(frame % 108000) / 30;
}

GxReplacement Place(const Model* model, const float* world, const Matrix* half, float alpha)
{
    if (sBatch.world.level < 0 || !model) return {};
    const Mesh* mesh = Replacement(*model, world);
    if (!mesh) {
        if (alpha > 0 && model->flags & kModelTransparent) sBatch.water.ModelSurface(*model, world, alpha);
        if (alpha >= 0.99f) gx_ground::Collect(*model, world);
        if (sBatch.world.level == LEVEL_ST2RAA && alpha >= 0.99f && Name(model->name) == "RAA_ParentShape Merged")
            return gx_ground::Lookouts(*model, world, sBatch);
        return {};
    }
    if (sBatch.models.size() >= 2048 || alpha < 0.98f) return {};
    const Matrix real = Fit(*mesh, model->box, world);
    const bool plant = mesh->name.starts_with("jungle_") || mesh->name.starts_with("pine") ||
                       mesh->name == "meadow_tuft" || mesh->name == "alpine_flowers";
    const bool bright = mesh->name.starts_with("plume_") || mesh->name.starts_with("shard_") || mesh->name.starts_with("orb_") ||
                        mesh->name.starts_with("dinky_") || mesh->name.starts_with("dream_mana") || mesh->name.starts_with("vein_") ||
                        mesh->name == "amethyst";
    const float shade = sBatch.world.level == LEVEL_ST1D3 ? 0.62f :
                        mesh->name.starts_with("pine") || mesh->name.starts_with("boulder") ? 0.72f : 0.88f;
    sBatch.models.push_back({mesh, real, half ? Fit(*mesh, model->box, half->data()) : real, alpha, plant ? 0.042f : 0.f,
                             bright ? 1.f : mesh->name == "dream_rosette" ? 0.61f : 0.f, bright ? 1.f : shade});
    return {0, unsigned(model->batchCount)};
}

void Cast(const Model* model, const float* matrices, const float* other, int count)
{
    if (sBatch.world.level >= 0 && sBatch.world.light.sunlight > 0)
        sBatch.shadow.Add(*model, matrices, other, count);
}

extern "C" const HostBatch* Gx__BindBanks(const Model* model, const void* colors)
{
    if (sBatch.world.level != LEVEL_ST2RAA || model->colorSetCount != 1 || !model->colorSets || colors != model->colorSets[0]) return nullptr;
    const auto* bank = gx_banks::Get(*model);
    return bank ? bank->Bind() : nullptr;
}

Batch Take(const float* projection)
{
    Batch b{sBatch.world, {}};
    b.models.swap(sBatch.models);
    std::swap(b.water, sBatch.water);
    b.water.Smooth();
    std::swap(b.shadow, sBatch.shadow);
    if (b.world.level >= 0) gx_ground::Gather(b, projection);
    return b;
}

bool Finish()
{
    const bool active = sBatch.world.level >= 0;
    gx_curve::End();
    sBatch.world = {};
    return active;
}
extern "C" void Gx__WaterGrid(const VertexBuffer* vertices, int width, int height, const float* world)
{
    if (sBatch.world.level >= 0 && vertices) sBatch.water.Grid(*vertices, width, height, world);
}
void Clear()
{
    sBatch = {};
    gx_paint::CancelQueued();
    gx_ground::Clear();
    gx_banks::Clear();
    gx_curve::Clear();
    gx_sun::Clear();
}
}
