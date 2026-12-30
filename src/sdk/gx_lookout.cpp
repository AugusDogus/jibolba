// Some lookouts stand alone. Five of them, though, were folded into a
// mountain, and their sides, decks and horns are three strips of that model.
#include "gx_ground.h"
#include "gx_geometry.h"
#include "gx_paint.h"
#include "gx_scenery.h"
#include "game/texture.h"
#include <algorithm>
#include <array>
#include <numbers>
#include <numeric>

namespace gx_ground {
namespace {
using namespace gx_geometry;
using namespace gx_scenery;

struct Deck {
    unsigned id;
    Point up, center, tip;
    float radius;

    void Include(Point a, Point b, Point c)
    {
        auto normal = Cross(b-a,c-a);
        if (normal.y < 0) normal = normal * -1;
        up = up + normal;
        center = center + (a+b+c) * (normal.y/3);
    }
    bool Finish()
    {
        if (!(up.y > 1)) return false;
        center = center * (1/up.y);
        radius = std::sqrt(up.y / (2*std::numbers::pi_v<float>));
        up = up * (1/std::sqrt(Dot(up,up)));
        tip = center;
        return up.y > 0.9f;
    }
    Matrix Fit(const Mesh& mesh) const
    {
        // In tools/baku/lookout.js the centre of the landing surface is
        // (-0.11,5.03,0.18) and the tallest tusk leans 0.35 to the left.
        const float angle = std::atan2(tip.x-center.x,tip.z-center.z) + std::atan2(0.35f,1.41f);
        const float scale = radius / 1.785f;
        const Point side = Cross(up,{std::sin(angle),0,std::cos(angle)});
        const Point x = side * (scale/std::sqrt(Dot(side,side))), y = up*scale, z = Cross(x,up);
        const float* b = mesh.bounds;
        const Point origin = center + x*(b[0]+0.11f) + y*(b[1]-5.03f) + z*(b[2]-0.18f);
        return {x.x*b[3],x.y*b[3],x.z*b[3],0, y.x*b[4],y.y*b[4],y.z*b[4],0,
                z.x*b[5],z.y*b[5],z.z*b[5],0, origin.x,origin.y,origin.z,1};
    }
};

std::string_view Name(const ModelBatch* b)
{
    if (!b || !b->material || !b->material->count || !b->hostVertices || b->hostCount < 3) return {};
    return gx_paint::Name(b->material->stages[0].texture);
}
}

GxReplacement Lookouts(const Model& model, const float* world, Batch& batch)
{
    if (!model.positions || model.positionCount != 2212) return {};
    unsigned first = 0;
    const ModelBatch* side = model.batches;
    while (side && Name(side) != "tower[wood].tga") {
        ++first;
        side = side->next;
    }
    if (!side || Name(side->next) != "swampwoodend[wood].tga") return {};
    const ModelBatch& top = *side->next;
    const ModelBatch* horns = top.next;
    if (Name(horns) != "horn2.tga") return {};
    const auto* mesh = Find("lookout");
    if (!mesh) return {};

    // Join triangles by shared position indices. Ignore the repeated
    // vertices joining one strip to the next, which span different decks.
    std::vector<unsigned> parent(model.positionCount);
    std::iota(parent.begin(), parent.end(), 0);
    auto root = [&](unsigned i) {
        while (i != parent[i]) i = parent[i];
        return i;
    };
    auto triangles = [&](auto visit) {
        const auto* v = (const U8*)&top + top.hostVertices;
        const unsigned stride = top.hostStride, kind = top.hostFormat & 3;
        unsigned a = Index(v,kind), b = Index(v+stride,kind);
        for (unsigned i = 2; i < top.hostCount; ++i) {
            const unsigned c = Index(v+i*stride,kind);
            if (a != b && a != c && b != c) visit(a,b,c);
            a = b;
            b = c;
        }
    };
    triangles([&](unsigned a, unsigned b, unsigned c) {
        parent[root(b)] = root(a);
        parent[root(c)] = root(a);
    });
    auto point = [&](unsigned i) {
        Point p;
        memcpy(&p,(const U8*)model.positions + i*sizeof p,sizeof p);
        return Transform(p,world);
    };
    std::vector<Deck> decks;
    triangles([&](unsigned a, unsigned b, unsigned c) {
        const auto id = root(a);
        auto at = std::find_if(decks.begin(),decks.end(),[&](const Deck& deck) { return deck.id == id; });
        if (at == decks.end()) at = decks.insert(at,Deck{id});
        at->Include(point(a),point(b),point(c));
    });
    if (decks.size() != 5) return {};
    for (auto& d : decks) if (!d.Finish()) return {};
    const auto* v = (const U8*)horns + horns->hostVertices;
    for (unsigned i = 0; i < horns->hostCount; ++i, v += horns->hostStride) {
        const Point p = Position(model,v,horns->hostFormat & 3,world);
        auto distance = [&](const Deck& d) { return Dot(p-d.center,p-d.center); };
        auto& d = *std::min_element(decks.begin(),decks.end(),[&](const Deck& a, const Deck& b) { return distance(a) < distance(b); });
        if (p.y > d.tip.y) d.tip = p;
    }
    for (const auto& d : decks) {
        const Matrix m = d.Fit(*mesh);
        batch.models.push_back({mesh,m,m,1,0,0,0.87f});
    }
    return {first,first+3};
}
}
