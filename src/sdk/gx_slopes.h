#pragma once
// The landscape has baked colours but no vertex normals. Reconstruct them
// across material and UV seams, while keeping ledges and overhangs sharp.
#include "gx_geometry.h"
#include <algorithm>
#include <array>
#include <vector>

namespace gx_sun {
class Slopes {
    using Point = gx_geometry::Point;
    struct Link {
        Point n;
        float weight;
        unsigned next;
    };
    std::vector<unsigned> first;
    std::vector<Link> links;

public:
    using Corners = std::array<unsigned,3>;
    explicit Slopes(unsigned count) : first(count) {}

    Point Add(Corners ids, Point a, Point b, Point c)
    {
        const Point n = Cross(b-a,c-a);
        const float area = std::sqrt(Dot(n,n));
        if (!(area > 0.00001f)) return {};
        const Point unit = n*(1/area);
        // Sine of the angle at each corner. Long skinny triangles should
        // have little influence at their narrow ends.
        const float ab = Dot(b-a,b-a), bc = Dot(c-b,c-b), ca = Dot(a-c,a-c);
        const float sides[] = {ab*ca,ab*bc,bc*ca};
        for (unsigned i = 0; i < 3; ++i) {
            auto& head = first[ids[i]];
            links.push_back({unit,area/std::sqrt(sides[i]),head});
            head = unsigned(links.size());
        }
        return unit;
    }

    Point At(unsigned id, Point face) const
    {
        Point sum{};
        // A terrain vertex usually meets six triangles. Keep pathological
        // fans from turning level loading into a quadratic walk.
        unsigned remaining = 128;
        for (unsigned at = first[id]; at;) {
            if (!remaining--) return face;
            const Link& other = links[at-1];
            // Ease out between 41 and 60 degrees. Sharing a vertex with
            // a wall must not tilt the light on the ground.
            const float smooth = std::clamp(4.f*Dot(face,other.n)-2.f,0.f,1.f);
            sum = sum + other.n*(smooth*other.weight);
            at = other.next;
        }
        return Dot(sum,sum) > 0 ? sum*(1/std::sqrt(Dot(sum,sum))) : face;
    }

    // Octahedral encoding. Three bytes per component fit exactly into
    // the two spare floats of a ray triangle. See land_normal in gx_relief.
    std::array<float,2> Pack(Corners ids, Point face) const
    {
        unsigned x = 0, y = 0;
        auto byte = [](float t) { return unsigned(std::round((t+1)*127.5f)); };
        for (unsigned i = 0; i < 3; ++i) {
            const auto n = At(ids[i],face);
            const float r = std::abs(n.x)+std::abs(n.y)+std::abs(n.z);
            if (!(r > 0)) continue;
            const float u = n.x/r, v = n.y/r;
            x |= byte(n.z < 0 ? std::copysign(1-std::abs(v),u) : u) << (8*i);
            y |= byte(n.z < 0 ? std::copysign(1-std::abs(u),v) : v) << (8*i);
        }
        return {float(x),float(y)};
    }
};
}
