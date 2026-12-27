// The tests of two shapes against each other, without a level (src/game/collision).
#include "case.h"

namespace {
ObbShape* OrientedBox(Case& t, float reach)
{
    Mtx33* turn = t.Put(t.Chance(4) ? Mtx33 {{ 1, 0, 0, 0, 1, 0, 0, 0, 1 }} : t.Turn());
    Vec3f* pos = t.Put(t.Vector(reach));
    Aabb* bounds = t.New<Aabb>();
    bounds->hi.Set(t.Range(0.2f, 6), t.Range(0.2f, 6), t.Range(0.2f, 6));
    bounds->lo = t.Chance(2) ? -bounds->hi : -bounds->hi + t.Vector(0.1f);
    ObbShape* box = t.New<ObbShape>();
    CALL(OrientedBox__Construct, box, turn, pos, bounds);
    return box;
}
AabbShape* StraightBox(Case& t, float reach)
{
    AabbShape* box = t.Make<AabbShape>();
    Vec3f center = t.Vector(reach), half(t.Range(0.2f, 6), t.Range(0.2f, 6), t.Range(0.2f, 6));
    box->Set(center - half, center + half);
    return box;
}
SphereShape* Ball(Case& t, float reach)
{
    SphereShape* s = t.Make<SphereShape>();
    s->Set(t.Vector(reach), t.Range(0.1f, 6));
    return s;
}
RayShape* Ray(Case& t)
{
    RayShape* ray = t.Make<RayShape>();
    ray->SetSegment(t.Vector(15), t.Vector(15));
    U32 kMode[] = { 0, 0x10, 0x20, 0x30 }, kSides[] = { 4, 8, 12 }, kRange[] = { 1, 2, 3 };
    ray->flags = kMode[t.Int(0, 3)] | kSides[t.Int(0, 2)] | kRange[t.Int(0, 2)];
    ray->t0 = t.Chance(2) ? 0.0f : t.Range(-0.5f, 0.5f);
    ray->t1 = t.Chance(2) ? 1.0f : t.Range(0.5f, 1.5f);
    ray->Begin();
    return ray;
}
}

TEST(BoxesWithBoxes)
{
    ObbShape *a = OrientedBox(t, 5), *b = OrientedBox(t, 5);
    ObbObbPair* pair = t.Make<ObbObbPair>(a, b);
    if (METHOD(ObbObbPair, Test, pair)) CALL(ObbObbPair__GetContact, pair, t.New<Vec3f>(), t.New<Vec3f>());
    AabbObbPair* straight = t.Make<AabbObbPair>((MarkPool*)0, StraightBox(t, 5), a);
    METHOD(AabbObbPair, Test, straight);
}
TEST(SpheresWithBoxes)
{
    SphereObbPair* pair = t.Make<SphereObbPair>((MarkPool*)0, Ball(t, 6), OrientedBox(t, 5));
    METHOD(SphereObbPair, Test, pair);
}
TEST(RaysWithBoxes)
{
    RayShape* ray = Ray(t);
    // Two boxes: the second hit is linked in front of the first one or takes its place.
    for (int i = 0; i < 2; i++) METHOD(RayObbPair, Test, (t.Make<RayObbPair>((MarkPool*)0, ray, OrientedBox(t, 5))));
}
TEST(RaysWithStraightBoxes)
{
    RayShape* ray = Ray(t);
    for (int i = 0; i < 2; i++) METHOD(RayAabbPair, Test, (t.Make<RayAabbPair>((MarkPool*)0, ray, StraightBox(t, 5))));
}
TEST(RaysWithSpheres)
{
    RayShape* ray = Ray(t);
    for (int i = 0; i < 2; i++) METHOD(RaySpherePair, Test, (t.Make<RaySpherePair>((MarkPool*)0, ray, Ball(t, 6))));
}
TEST(Octree)
{
    OctreeCube* cube = t.New<OctreeCube>();
    cube->center = t.Vector(10);
    cube->half = t.Range(0.5f, 12);
    Vec3f *from = t.Put(t.Vector(25)), *to = t.Put(t.Vector(25));
    float margin = t.Range(0, 0.1f);
    CALL(OctreeCube__FindSegmentEntry, margin, cube, from, to, t.New<Vec3f>());
    CALL(OctreeCube__FindSegmentExit, margin, cube, from, to, t.New<Vec3f>());
    CALL(OctreeCube__FindExitFace, cube, from, to);
    CALL(OctreeCube__ClipSegment, cube, from, to);
}
TEST(ChainPoints)
{
    BoneChain* chain = t.New<BoneChain>();
    chain->count = t.Int(2, 6);
    chain->links = t.New<ChainLink>(6);
    chain->scale = t.Range(0.5f, 2);
    Vec3f p = t.Vector(10);
    for (int i = 0; i < chain->count; i++, p = p + t.Vector(4)) chain->links[i].pos = p;
    S32* link = t.Put((S32)t.Int(-1, 6));
    F32* fraction = t.New<F32>();
    Vec3f *point = t.Put(t.Vector(12)), *nearest = t.New<Vec3f>();
    CALL(BoneChain__FindNearestPointFrom, chain, point, nearest, link, fraction);
    CALL(BoneChain__FindNearestPoint, chain, point, nearest, link, fraction);
}
