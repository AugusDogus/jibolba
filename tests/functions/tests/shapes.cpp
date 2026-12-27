// Boxes, planes, rectangles, triangles (src/game/math, src/game/collision).
#include "case.h"

namespace {
Aabb Box(Case& t, float size)
{
    Vec3f a = t.Vector(size), b = t.Vector(size);
    Aabb box;
    box.lo = MinN(a, b);
    box.hi = MaxN(a, b);
    return box;
}
}

TEST(Boxes)
{
    Aabb *a = t.Put(Box(t, 20)), *b = t.Put(Box(t, 20)), *out = t.New<Aabb>();
    Vec3f* p = t.New<Vec3f>(6);
    t.Fill(p, 20, 0, 6);
    CALL(AABB__SetEmpty, out);
    CALL(AABB__AddPoint, out, p);
    CALL(AABB__AddPoints, out, p, t.Int(0, 6));
    CALL(AABB__ContainsPoint, a, p);
    CALL(AABB__GetCenter, a);
    CALL(AABB__Intersect, a, b, t.Chance(4) ? (Aabb*)0 : out);
    Sphere* s = t.New<Sphere>();
    s->center = t.Vector(25);
    s->radius = t.Range(0, 10);
    CALL(AABB__OverlapsSphereBounds, a, s);
    CALL(AABB__Transform, a, out, t.Put(t.Place(50)));
    Mtx33 turn = t.Turn();
    Vec3f v = t.Vector(20);
    CALL(AABB__IncludeTransformedPoint, t.Put(turn), &a->lo, &a->hi, v.x, v.y, v.z);
    Vec3f* axes = t.New<Vec3f>(3);
    for (int i = 0; i < 3; i++) { float l = t.Range(0.1f, 20); axes[i].Set(turn.m[3 * i] * l, turn.m[3 * i + 1] * l, turn.m[3 * i + 2] * l); }
    CALL(Box__ContainsPoint, axes, t.Put(t.Vector(10)), p);
}
TEST(Rectangles)
{
    RectXZ* r = t.New<RectXZ>();
    CALL(Rect__SetFromAabbXZ, r, t.Put(Box(t, 100)));
    CALL(Rect__ExpandToSquare, r);
    CALL(Triangle__EdgeSign, t.Chance(4) ? t.Range(-1e-6f, 1e-6f) : t.Range(-5, 5));
    CALL(Triangle__IsInsideFromEdgeSigns, t.Int(0, 2), t.Int(0, 2), t.Int(0, 2));
}
TEST(Planes)
{
    int count = t.Int(0, 6);
    Vec3f* p = t.New<Vec3f>(6);
    t.Fill(p, 20, 0, 6);
    // Points in one place or on a line now and then.
    if (t.Chance(5)) for (int i = 1; i < 6; i++) p[i] = t.Chance(2) ? p[0] : p[0] + p[1] * (float)i;
    Vec3f *up = t.Put(t.Chance(8) ? Vec3f(0, 0, 0) : t.Vector(2)), *axis = t.Put(t.Unit());
    CALL(Points__FitPlane, count, p, up, t.New<Vec3f>(), t.New<Vec3f>());
    CALL(Points__FitPlaneAlongAxis, count, p, up, axis, t.New<Vec3f>(), t.New<Vec3f>());
    Plane* plane = t.New<Plane>();
    plane->n = t.Unit();
    plane->d = t.Range(-20, 20);
    CALL(Plane__MirrorPoint, plane, p, t.New<Vec3f>());
}

// The 25 functions that cut a segment with a rectangle, one for each pair of regions (3 columns, 3 rows) that its ends can lie in.
#include "math/clip_rect.h"
#define CLIP_REGIONS(X) X(0, 4) X(0, 5) X(0, 7) X(0, 8) X(1, 3) X(1, 4) X(1, 5) X(1, 6) X(1, 7) X(1, 8) X(2, 3) X(2, 4) X(2, 6) X(2, 7) X(3, 4) X(3, 5) X(3, 7) X(3, 8) \
    X(4, 4) X(4, 5) X(4, 6) X(4, 7) X(4, 8) X(5, 6) X(5, 7)
TEST(ClippedSegments)
{
    ClipRect* r = t.New<ClipRect>();
    r->Set(-10, -6, t.Range(-5, 12), t.Range(-2, 9));
    auto in = [&](int region) {
        float x0 = r->minX, x1 = r->maxX, z0 = r->minZ, z1 = r->maxZ;
        auto at = [&](int k, float low, float high) { return k == 0 ? low - t.Range(0.01f, 9) : k == 2 ? high + t.Range(0.01f, 9) : low + (high - low) * t.Range(0.001f, 0.999f); };
        float x = at(region % 3, x0, x1), z = at(region / 3, z0, z1);
        return t.Put(Vec3f(x, t.Range(-5, 5), z));
    };
#define X(a, b) METHOD(ClipRect, Clip##a##b, r, in(a), in(b), t.New<Vec3f>(), t.New<Vec3f>());
    CLIP_REGIONS(X)
#undef X
}
