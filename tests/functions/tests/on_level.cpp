// Searches in a level: rays, boxes and spheres against its ground, its boxes and its actors, and its paths.
#include "case.h"

namespace {
Vec3f Near(Case& t, float reach)
{
    CAvatar* tak = gWorld->players[0];
    Vec3f center = tak ? tak->CActor::pos : Vec3f(0, 0, 0);
    return center + Vec3f(t.Range(-reach, reach), t.Range(-15, 15), t.Range(-reach, reach));
}
void Cast(Case& t, CStageEntity* query)
{
    if (t.Chance(2)) query->includeMask = kLayerTerrain;
    t.Follow<Contact>();
    t.Follow<Touch>();
    gCollision->pool.Rewind();
    PooledListChunk* found = t.Make<PooledListChunk>((MarkPool*)0);
    CCollisionMgr* collision = t.Same("gCollision", gCollision);
    METHOD(CCollisionMgr, Cast, collision, found, t.Same("gCollisionPool", &gCollision->pool), query);
    t.Found(found->items != 0);
}
}

LEVEL_TEST(GroundSearch)
{
    Vec3f p = Near(t, 80);
    U16* color = t.New<U16>();
    float y = CALL(Leaf__FindGround, p.x, p.z, p.y, t.Range(0, 20), t.New<Vec3f>(), color);
    t.Found(y != p.y);
}
LEVEL_TEST(LineSearch)
{
    CQueryLine* query = t.Make<CQueryLine>();
    query->ray.SetSegment(Near(t, 60), Near(t, 60));
    query->ray.SetMode(t.Int(0, 3) << 4);
    Cast(t, query);
}
LEVEL_TEST(HeightSearch)
{
    CQueryXZ* query = t.Make<CQueryXZ>();
    query->Set(Near(t, 80));
    Cast(t, query);
}
LEVEL_TEST(BoxSearch)
{
    CQueryAabb* query = t.Make<CQueryAabb>();
    // Not larger: a box that touches a thousand triangles or more finds nothing on the console, whose pool for the results is then full. Here it is not.
    Vec3f center = Near(t, 60), half(t.Range(0.1f, 3), t.Range(0.1f, 3), t.Range(0.1f, 3));
    query->box.Set(center - half, center + half);
    Cast(t, query);
}
LEVEL_TEST(SphereSearch)
{
    CQuerySphere* query = t.Make<CQuerySphere>();
    query->sphere.Set(Near(t, 60), t.Range(0.1f, 5));
    Cast(t, query);
}
LEVEL_TEST(TurnedBoxSearch)
{
    CQueryObb* query = t.Make<CQueryObb>();
    Mtx33* turn = t.Put(t.Turn());
    Vec3f* pos = t.Put(Near(t, 60));
    Aabb bounds;
    bounds.hi.Set(t.Range(0.1f, 5), t.Range(0.1f, 5), t.Range(0.1f, 5));
    bounds.lo = -bounds.hi;
    CALL(OrientedBox__Construct, &query->box, turn, pos, t.Put(bounds));
    Cast(t, query);
}
LEVEL_TEST(PathSearch)
{
    PathManager* paths = t.Same("gPathMgr", gPathMgr);
    Vec3f p = Near(t, 100);
    Path* found = CALL(PathManager__FindNearestPath, paths, p, t.Chance(2) ? -1 : (int)t.Bits());
    if (PathManager__FindNearestPath(gPathMgr, p, -1)) t.Found(found != 0);       // not every level has paths
}
