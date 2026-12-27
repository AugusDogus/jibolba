// Comparisons with 0 / 0. The console's compiler had -ffast-math, so most of its tests let a NaN into what they guard (docs/port.md). The run with
// --zeros finds such places too, where made-up numbers can lead to them.
#include "case.h"
#include <algorithm>
#include <cmath>

static float OrNan(Case& t, float f) { return t.Chance(3) ? NAN : f; }

// Scripts compare variables that hold the integer -1 as a float, which is a NaN.
TEST(ScriptsCompareNan)
{
    ts_Actor* ts = t.New<ts_Actor>();
    ts_Thread* thread = t.New<ts_Thread>();
    ts->threads[1] = thread;
    thread->script = (ts_Script*)t.New<S32>(sizeof(ts_Script) / 4);      // without texts of labels
    thread->stack = t.New<F32>(4);
    thread->stackTypes = t.New<U8>(4);
    for (int i = 0; i < 2; i++) {
        bool number = t.Chance(4);
        S32 integer = t.Int(-3, 3);
        if (number) memcpy(&thread->stack[i], &integer, 4);
        else thread->stack[i] = OrNan(t, t.Range(-3, 3));
        thread->stackTypes[i] = number ? TS_INT : TS_FLOAT;
    }
    thread->sp = 1;
    CALL(AnimScript__OpCompareStack, ts, 1, (S32**)0);
}
TEST(AnglesOfNan)
{
    CSimple* actor = t.New<CSimple>();
    actor->angles = t.Vector(3);
    if (t.Chance(3)) actor->angles.y = NAN;
    CALL(CSimple__RotateToYAngleRotVel, actor, OrNan(t, t.Range(-10, 10)), t.Range(0.1f, 5), t.Range(0, 1), 0.0f);
}
TEST(ReachWithoutGravity)
{
    CAvatar* tak = t.New<CAvatar>();
    AvatarRoamGoTo* goTo = t.New<AvatarRoamGoTo>();
    goTo->avatar = tak;
    goTo->mode = t.New<AvatarModeRoam>();
    goTo->mode->tuning.air = t.New<AvatarAirTuning>();
    goTo->mode->tuning.air->SpeedTimeConstant = t.Range(0.1f, 1);
    tak->CActor::pos = t.Vector(20);
    tak->vel = t.Vector(8);
    if (t.Chance(2)) tak->vel.y = 0;
    CALL(AvatarRoamGoTo__CanReach, goTo, t.Put(t.Vector(20)), t.Range(0.1f, 2), t.Range(1, 10), t.Range(0, 1));
}
TEST(BallisticPathWithoutTime)
{
    BallisticPath* path = t.New<BallisticPath>();
    path->active = path->hasTarget = 1;
    path->to = t.Vector(10);
    path->time = t.Range(0, 1);
    path->duration = OrNan(t, t.Range(0, 1));
    CALL(MathUtil__AdvanceBallisticPath, path, t.Put(t.Vector(5)), t.Put(t.Vector(5)), 0.0f, 0.1f);
    CALL(MathUtil__AdvanceBallisticPathTime, path, 0.1f);
}

// ---- Chains of bones ----

// A segment along an axis of the box has no cross product with it, and that test is 0 / 0. The console takes this for the smallest overlap, and along z
// the way out is no number then. Here it says nothing: another test has to give a way out, not longer than those along the axes of the box.
TEST(SegmentsAlongBoxes)
{
    int axis = t.Int(0, 2);
    Vec3f center = t.Vector(2), half(0, 0, 0), ext(t.Range(0.1f, 2), t.Range(0.1f, 2), t.Range(0.1f, 2)), push(0, 0, 0);
    (&half.x)[axis] = t.Range(-2, 2);
    F32 depthSq = 0;
    int contact = DynamicBoneChain__TestSegmentBox(0, 0, &center, &half, &ext, &depthSq, &push);
    if (!contact) return;
    float least = 1e9f;
    for (int i = 0; i < 3; i++) least = std::min(least, (&ext.x)[i] + std::fabs((&half.x)[i]) - std::fabs((&center.x)[i]));
    t.Expect("the way out of a box is not the shortest", depthSq <= least * least * 1.00001f, 1);
    if (contact == 7) t.Expect("the way out of a box over an edge is a number", std::isfinite(LenSq(push)), 1);
}
// Beside the axes both have the same numbers.
TEST(SegmentsNearlyAlongBoxes)
{
    int axis = t.Int(0, 2);
    Vec3f half(t.Range(0.01f, 0.02f), t.Range(0.01f, 0.02f), t.Range(0.01f, 0.02f)), ext(t.Range(0.1f, 2), t.Range(0.1f, 2), t.Range(0.1f, 2));
    (&half.x)[axis] = t.Range(-2, 2);
    CALL(DynamicBoneChain__TestSegmentBox, (DynamicBoneChain*)0, (ObbShape*)0, t.Put(t.Vector(2)), t.Put(half), t.Put(ext), t.New<F32>(), t.New<Vec3f>());
}
static DynamicBoneChain* Chain(Case& t)
{
    DynamicBoneChain* chain = t.New<DynamicBoneChain>();
    chain->count = 4;
    chain->scale = 1;
    chain->links = t.New<ChainLink>(4);
    chain->nodes = t.New<ChainNode>(4);
    for (int i = 0; i < 4; i++) {
        *(Mtx33*)&chain->links[i].rot = t.Turn();
        chain->links[i].pos = i && t.Chance(4) ? chain->links[i - 1].pos : t.Vector(3);
        chain->nodes[i].restLengthSq = t.Range(0.1f, 2);
        chain->nodes[i].activeInvMass = t.Chance(4) ? 0 : t.Range(0.1f, 2);
    }
    return chain;
}
TEST(LinksOfNan)
{
    DynamicBoneChain* chain = Chain(t);
    int link = t.Int(1, 3);
    Mat33 *frame = t.New<Mat33>(), *out = t.New<Mat33>();
    *(Mtx33*)frame = t.Turn();
    if (t.Chance(2)) (&chain->links[link].pos.x)[t.Int(0, 2)] = NAN;
    CALL(BoneChain__GetLinkRotation, (BoneChain*)chain, link, frame, out);
}
TEST(BendsEmptyLinks) { CALL(DynamicBoneChain__BendLinkToPoint, Chain(t), t.Put(t.Vector(3)), t.Int(0, 3), t.Put((S32)3)); }

// ---- Cameras ----

TEST(SwingFromAbove)
{
    TakBanjoCamera* camera = t.New<TakBanjoCamera>();
    CActor* target = t.New<CActor>();
    camera->target = target;
    target->rot = t.Turn();
    target->pos = camera->eye = t.Vector(10);
    if (t.Chance(2)) camera->eye.y += 3;
    else camera->eye += t.Vector(5);
    CALL(TakBanjoCamera__SwingBehindTarget, camera);
}
