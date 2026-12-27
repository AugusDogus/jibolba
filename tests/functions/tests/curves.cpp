// Curves and paths (src/game/paths).
#include "case.h"

extern F32 gPathsMaxX, gPathsMinX, gPathsMaxZ, gPathsMinZ, gPathsSquareEnd, gPathsSquareStart;
extern Vec3f gPathsSquareOffset;

namespace {
// Knots at some distance from each other, now and then a closed path. Bezier: with two handles behind each knot.
struct Knots { Vec3f* points; int count; };
Knots MakeKnots(Case& t, int segments, int step)
{
    Knots k = { t.New<Vec3f>(segments * step + 1), segments * step + 1 };
    Vec3f p = t.Vector(100);
    for (int i = 0; i < k.count; i++) {
        k.points[i] = p;
        p = p + t.Vector(i % 7 == 6 ? 0.5f : 12.0f);
    }
    if (segments > 1 && t.Chance(3)) k.points[k.count - 1] = k.points[0];
    return k;
}
// The constructors.
SplinePath* ConstructSpline(SplinePath* self, const char* name, Vec3f* points, int count, int step, int open) { return new (self) SplinePath(name, points, count, step, open); }
BezierPath* ConstructBezier(BezierPath* self, const char* name, Vec3f* points, int count, int open) { return new (self) BezierPath(name, points, count, open); }
TrackPath* ConstructTrack(TrackPath* self, const char* name, Vec3f* points, int count, SplinePath* track) { return new (self) TrackPath(name, points, count, track); }
CopiedBezierPath* ConstructCopied(CopiedBezierPath* self, const char* name, Vec3f* points, int count, int open) { return new (self) CopiedBezierPath(name, points, count, open); }

void Bounds(Case& t)
{
    t.Global("gPathsMaxX", &gPathsMaxX);
    t.Global("gPathsMinX", &gPathsMinX);
    t.Global("gPathsMaxZ", &gPathsMaxZ);
    t.Global("gPathsMinZ", &gPathsMinZ);
    t.Global("gPathsSquareEnd", &gPathsSquareEnd);
    t.Global("gPathsSquareStart", &gPathsSquareStart);
    t.Global("gPathsSquareOffset", &gPathsSquareOffset);
}
void AskSpline(Case& t, SplinePath* path)
{
    for (int i = 0; i < 3; i++) {
        float d = t.Range(-5, path->length + 5);
        Vec3f p = path->points[t.Int(0, path->pointCount - 1)] + t.Vector(15);
        float limit = t.Range(0, 30);
        int axis = t.Int(0, 2);
        CALL(SplinePath__WrapDistance, path, d);
        CALL(SplinePath__FindSegment, path, d);
        METHOD(SplinePath, EvaluateAtDistance, path, d);
        d = t.Range(-5, path->length + 5);
        METHOD(SplinePath, GetTangentAtDistance, path, d);
        METHOD(SplinePath, GetNearestDistance, path, p);
        CALL(SplinePath__FindNearestControlPoint, path, p);
        CALL(SplinePath__FindNearestControlPointInRange, path, p, axis, limit);
        p = p + t.Vector(5);
        METHOD(SplinePath, GetNearestDistanceInRange, path, p, limit, axis);
        p = p + t.Vector(5);
        METHOD(SplinePath, GetDistanceSquaredAt, path, p);
        METHOD(SplinePath, GetSegmentBounds, path, t.New<S32>(), t.New<S32>(), d);
    }
    CALL(SplinePath__GetSegmentStart, path, t.Int(0, path->segmentCount - 1));
    CALL(CPath__GetLength, path);
    CALL(Path__IsClosed, path);
}
}

TEST(SplinePaths)
{
    Bounds(t);
    int step = t.Int(1, 3);
    Knots k = MakeKnots(t, t.Int(1, 9), step);
    SplinePath* path = t.New<SplinePath>();
    t.Call("SplinePath__Construct", ConstructSpline, path, t.Text("Spline"), k.points, k.count, step, t.Int(0, 1));
    CALL(SplinePath__BuildSegments, path);
    CALL(Path__SetMeasureHeight, path, t.Int(0, 1));
    AskSpline(t, path);
    F32* along = t.New<F32>();
    Vec3f *a = t.Put(t.Vector(20)), *b = t.Put(t.Vector(20)), *p = t.Put(t.Vector(20));
    CALL(Path__DistanceSquared, path, a, b);
    CALL(Path__DistanceSquaredToSegment, path, p, a, b, t.Chance(4) ? (F32*)0 : along);
}
TEST(BezierPaths)
{
    Bounds(t);
    Knots k = MakeKnots(t, t.Int(1, 7), 3);
    BezierPath* path = t.New<BezierPath>();
    t.Call("BezierPath__Construct", ConstructBezier, path, t.Text("Bezier"), k.points, k.count, t.Int(0, 1));
    CALL(BezierPath__MeasureSegments, path);
    AskSpline(t, path);
    for (int i = 0; i < 4; i++) {
        float d = t.Range(0, path->length);
        METHOD(BezierPath, EvaluateAtDistance, path, d);
        METHOD(BezierPath, GetTangentAtDistance, path, t.Chance(2) ? d : t.Range(0, path->length));
        METHOD(BezierPath, GetDerivativeAtDistance, path, t.Chance(2) ? d : t.Range(0, path->length));
    }
}
TEST(OtherPaths)
{
    Bounds(t);
    // The track is closed: for the last knot of an open one the console reads behind its array, see KnotDistances.
    Knots k = MakeKnots(t, t.Int(2, 8), 3), beside = MakeKnots(t, t.Int(1, 5), 3);
    k.points[k.count - 1] = k.points[0];
    BezierPath* track = t.New<BezierPath>();
    t.Call("BezierPath__Construct", ConstructBezier, track, t.Text("Track"), k.points, k.count, 0);
    TrackPath* path = t.New<TrackPath>();
    t.Call("TrackPath__Construct", ConstructTrack, path, t.Text("Beside"), beside.points, beside.count, (SplinePath*)track);
    CopiedBezierPath* copied = t.New<CopiedBezierPath>();
    t.Call("CopiedBezierPath__Construct", ConstructCopied, copied, t.Text("Copied"), k.points, k.count, 0);
    CALL(CopiedBezierPath__Transform, copied, t.Put(t.Place(100)));
}
// The knots of an open path. No segment starts at the last one, and the console reads behind the array there, so it is only asked for the others.
TEST(KnotDistances)
{
    Bounds(t);
    Knots k = MakeKnots(t, t.Int(2, 8), 3), beside = MakeKnots(t, t.Int(1, 5), 3);
    k.points[k.count - 1] = k.points[0] + Vec3f(200, 0, 0);
    BezierPath* track = t.New<BezierPath>();
    t.Call("BezierPath__Construct", ConstructBezier, track, t.Text("Track"), k.points, k.count, 1);
    for (int i = 0; i < track->segmentCount; i++) CALL(SplinePath__GetSegmentStart, track, i);
    t.Expect("distance of the last knot", SplinePath__GetSegmentStart(track, track->segmentCount), track->length);
    beside.points[beside.count - 1] = track->points[track->pointCount - 1];
    TrackPath path("Beside", beside.points, beside.count, track);
    t.Expect("end of a path that ends at the last knot of its track", path.segments[0].start + path.length, track->length);
}
TEST(PathGroups)
{
    PathManager* m = t.Make<PathManager>();
    static const char* const kNames[] = { "Path", "Rail", "path2", "CIRCUITA", "Water", "r" };
    for (int i = 0; i < 5; i++) CALL(PathManager__AddGroup, m, t.Text(kNames[t.Int(0, 5)]), 1u << t.Int(0, 6), t.Int(-1, 2));
    char* name = t.Text(kNames[t.Int(0, 5)]);
    PathGroup* group = CALL(PathManager__FindGroup, m, name);
    if (group) CALL(PathManager__GetGroupMask, m, name);
    CALL(PathManager__FindFirstPath, m, name);
    CALL(PathManager__FindPath, m, name, t.Int(0, 127));
    CALL(Path__ComparePrefix, t.Text(kNames[t.Int(0, 5)]), name);
}
TEST(BezierCurves)
{
    BezierCurve* curve = t.New<BezierCurve>();
    t.Fill(curve, 50, 0);
    CALL(BezierCurve__Evaluate, curve, t.New<Vec3f>(), t.Chance(3) ? (Vec3f*)0 : t.New<Vec3f>(), t.Range(-0.2f, 1.2f));
    CALL(Bezier__Evaluate, &curve->p[0], &curve->p[1], &curve->p[2], &curve->p[3], t.Chance(3) ? (Vec3f*)0 : t.New<Vec3f>(), t.New<Vec3f>(), t.Range(-0.2f, 1.2f));
}
TEST(KeyCurves)
{
    int count = t.Int(1, 7);
    KeyCurve* curve = t.NewWithArray<KeyCurve, KeyCurveKey>(count);
    float time = t.Range(-2, 5);
    for (int i = 0; i < count; i++) {
        float next = time + t.Range(0.1f, 3);
        KeyCurveKey& key = curve->keys[i];
        key.time = time;
        key.time1 = time + (next - time) * t.Range(0, 1);
        key.time2 = time + (next - time) * t.Range(0, 1);
        key.value = t.Range(-10, 10);
        key.value1 = t.Range(-10, 10);
        key.value2 = t.Range(-10, 10);
        time = next;
    }
    curve->lastKey = count - 1;
    curve->startTime = curve->keys[0].time;
    curve->endTime = curve->keys[count - 1].time;
    KeyCurveReader* reader = t.New<KeyCurveReader>();
    CALL(KeyCurveReader__Start, reader, curve);
    char* channel = t.Text("x");
    float at = curve->startTime - 0.5f;
    for (int i = 0; i < 8; i++) {
        CALL(KeyCurveReader__Evaluate, reader, (const char*)channel, at);
        at = t.Chance(6) ? t.Range(curve->startTime, curve->endTime) : at + t.Range(0, 1.5f);
    }
}
