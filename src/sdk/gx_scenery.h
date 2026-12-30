#pragma once
// Original meshes and their placements for one scene pass. No pointer to the game's heap
// survives collection. Camera and moving instances have two poses for 60 Hz.
#include "../include/port/scene_fog.h"
#include "../include/port/scenery.h"
#include "gx_sun.h"
#include "gx_curve.h"
#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

struct Model;
struct VertexBuffer;

namespace gx_scenery {
using Matrix = std::array<float, 16>;
struct Mesh {
    std::string_view name;
    uint32_t base, first, count;
    float bounds[6];       // minimum, size
};
const Mesh* Find(std::string_view name);

// Matches the surface styles in gx_gallery's paint shader.
enum class Surface : uint8_t { Standard, Pine, Boulder, Butterfly, Geode, Prop, WeatheredStone, CarvedWood };
struct Placement {
    const Mesh* mesh;
    Matrix world, half;
    float alpha, wind, glow, tint;
    Surface surface = Surface::Standard;
    bool fog = true;
};
struct Light {
    float x, y, z, radius;         // in camera space
    std::array<float,3> colour;
    float intensity;
};
struct Air {
    enum Kind : uint32_t { Still, Pollen, Fireflies, Snow, Embers, Starlight };
    Kind kind;
    uint32_t count;
    using Colonies = std::array<gx_sun::Row, 12>;
    Colonies colonies{};  // world position and phase at the host plant
};
struct World {
    Matrix camera{}, halfCamera{};
    float time = 0;
    float playerDepth = 6.3f, halfPlayerDepth = 6.3f;
    int level = -1;
    gx_sun::Light light;
    gx_sun::Map map;
    Air air{};
};
struct Water {
    struct Vertex {
        float x, y, z;
        std::array<uint8_t,4> surface;    // normal and coverage, unorm8x4
    };
    std::vector<Vertex> vertices;
    std::vector<uint16_t> strips;
    uint32_t reflectionCount = 0;  // index count before adding the spray
    void ModelSurface(const Model& model, const float* m, float alpha);
    void Grid(const VertexBuffer& vertices, int width, int height, const float* m);
    void Smooth();
};
struct Batch {
    World world;
    std::vector<Placement> models;
    Water water;
    gx_curve::Shadow shadow;
    unsigned Lights(bool halfway, std::span<Light> out) const;
};

void Begin(int level, unsigned frame, const float* camera, const Matrix& halfCamera, const SceneNode* tree, unsigned scene);
GxReplacement Place(const Model* model, const float* world, const Matrix* half, float alpha, bool fog);
GxReplacement Cast(const Model* model, float* matrices, float* other, int count, float distance, float alpha, bool fog);
Batch Take(const float* projection);
bool Finish();  // true for a world that gets the final colour pass
void Clear();
void Start();
void Draw(const Batch& batch, bool halfway, const float* view, const float* projection, const GxSceneFog& fog);
void Forget();
}
