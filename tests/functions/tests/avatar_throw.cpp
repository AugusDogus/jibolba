#include "case.h"

namespace {
AvatarRoamGoTo* FallingAvatar(Case& t, float gravity)
{
    CAvatar* tak = t.New<CAvatar>();
    AvatarModeRoam* roam = t.New<AvatarModeRoam>();
    AvatarRoamGoTo* goTo = t.New<AvatarRoamGoTo>();
    goTo->avatar = tak;
    goTo->mode = roam;
    roam->tuning.air = t.New<AvatarAirTuning>();
    roam->tuning.air->SpeedTimeConstant = t.Range(0.1f, 1);
    roam->tuning.air->TargetSpeedBuffer = t.Range(1, 2);
    tak->tuning.Gravity = gravity;
    tak->CActor::pos = tak->stepPos = t.Vector(20);
    tak->vel = tak->stepVel = t.Vector(8);
    goTo->goal = t.Vector(20);
    goTo->speedLimit = t.Range(1, 10);
    return goTo;
}
AvatarGoal* Goal(Case& t, int kind)
{
    AvatarGoal* to = t.New<AvatarGoal>();
    to->pos = t.Vector(20);
    to->kind = kind;
    to->height = t.Range(0, 5);
    return to;
}
}

TEST(Throws)
{
    AvatarRoamGoTo* goTo = FallingAvatar(t, t.Range(1, 20));
    CALL(AvatarRoamGoTo__Launch, goTo, Goal(t, t.Int(AVATAR_GOAL_SPEED, AVATAR_GOAL_ABOVE_BOTH_2)));
    CALL(AvatarRoamGoTo__ComputeSteering, goTo, t.New<F32>(), t.New<F32>());
    CALL(AvatarRoamGoTo__CanReach, goTo, t.Put(t.Vector(20)), t.Range(0.1f, 2), t.Range(1, 10), t.Range(0, 1));
}
// Only throws with a speed: those to a height divide 0 by 0 on the console, and are refused here.
TEST(ThrowsWithoutGravity)
{
    AvatarGoal* to = Goal(t, AVATAR_GOAL_SPEED);
    to->height = t.Range(0.1f, 5);
    CALL(AvatarRoamGoTo__Launch, FallingAvatar(t, 0), to);
}
TEST(SteersWithoutGravity)
{
    AvatarRoamGoTo* goTo = FallingAvatar(t, 0);
    if (t.Chance(2)) goTo->avatar->stepVel.y = goTo->avatar->vel.y = 0;
    CALL(AvatarRoamGoTo__ComputeSteering, goTo, t.New<F32>(), t.New<F32>());
}
