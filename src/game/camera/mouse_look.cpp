// Looking around with the mouse, for the host only.
//
// The game's own camera follows the player like something on a string: it has a speed, walls make it take the player's way, and where it looks is measured from where
// it is. The C stick only pushes it. A mouse has to turn the view at once and as far as the hand moves, so from its first movement on this file has the camera: the
// place of the mouse gives the direction, the camera hangs behind the player in that direction, and walls only bring it nearer. Heights and distances are still those
// of the level and its scripts.
//
// The view stays where the mouse has left it as long as the player goes by the view. Where left and right turn him or what he rides, the game's camera takes over again
// when the mouse rests, and swings behind him. It also has the view in cutscenes, while a script shows something, and after the C stick was used.
//
// Without a movement of a mouse nothing in here ever happens, so the runs of controllers and of older tapes are the same as without this file.
#include "game/functions.h"
#include "game/actor_types.h"
#include "game/avatar.h"
#include "game/avatar_modes.h"
#include "game/camera.h"
#include "game/engine.h"
#include "game/level.h"
#include "game/query.h"
#include "game/water.h"
#include "game/world.h"
#include "game/inline/helpers.h"
#include "port/between.h"
#include "port/mouse_look.h"

namespace {
struct Look {
    int isUsed;             // the mouse has turned the view, and the C stick not since then
    int holds;              // has the camera
    float right, up;        // in this picture, radians
    float rest;             // seconds since the last movement
    float yaw;              // of the view, degrees
    float rise;             // degrees that the camera is higher than the level wants it; negative: it looks up
    float height, distance; // of the camera from the player as the level wants them, both positive
    float room;             // how far away from the player it is
};
Look sLooks[4];

const float kHighest = 65.0f, kLowest = -35.0f;     // of the camera above the player, degrees
const float kReturnsAfter = 1.5f;                   // seconds
const float kLiftPerDegree = 1.5f / 60.0f;          // looking up, the camera and the point behind which it hangs go up, as with the C stick: the player goes down in the picture
const float kEyeSize = 0.3f;                        // that the camera keeps away from walls
const float kNearest = 0.4f;
const float kHeightRate = 3.0f, kDistanceRate = 5.0f;

Look& Of(const FollowCamera* camera) { return sLooks[camera->target->playerIndex & 3]; }

// ---- When ----

int IsCutscene() { return gGame->cutscenePlayer->IsRunning() || gGame->cutscenePlayer->bottomBar; }

// The camera belongs to a script, or the level never lets go of it.
int IsHeld(const FollowCamera* camera)
{
    return (camera->target->ts->scriptFlags & kScriptCamTarget) || (camera->flags & kFollowUseTargetHeading)
        || camera->mode != kFollowChase || (Level() == LEVEL_D_GLIDE && gWorld->GetPlayer(0)->cameraOverridden);
}

// Whether the stick means a direction on the screen. Otherwise left and right turn the player.
int GoesByView(const CAvatar* avatar)
{
    switch (avatar->mode) {
    case AVATAR_MODE_MOUNT: {
        AvatarModeMount* mount = (AvatarModeMount*)(AvatarMode*)avatar->modes[AVATAR_MODE_MOUNT];
        if (!AvatarModeMount__IsMover(mount)) return 0;
        const int type = ((CSimple*)AvatarModeMount__GetMover(mount))->actorType;
        return type == ACTOR_RHINO || type == 15;
    }
    case AVATAR_MODE_SWIM: {
        const AvatarModeSwim* swim = (const AvatarModeSwim*)(AvatarMode*)avatar->modes[AVATAR_MODE_SWIM];
        return (const void*)(AvatarSwimState*)swim->state == &swim->surface;
    }
    case AVATAR_MODE_ZIPLINE: case AVATAR_MODE_ROPE: case AVATAR_MODE_UPDRAFT: return 0;
    default: return 1;
    }
}

int IsTaken(const FollowCamera* camera) { return IsCutscene() || IsHeld(camera); }

int WantsCamera(const FollowCamera* camera)
{
    const Look& look = Of(camera);
    return look.isUsed && !IsTaken(camera) && (look.rest < kReturnsAfter || GoesByView(camera->target));
}

// ---- The arm from the player to the camera ----

float BaseRise(const Look& look) { return Deg(Atan2(look.height, look.distance)); }
float FullLength(const Look& look) { return sqrtf(look.height * look.height + look.distance * look.distance); }
// How much higher than the focus the point is behind which the camera hangs. Looking up, less when a wall has brought it near, or the player would not be in the
// picture any more; and nearer still it looks over his head and not into his hair, unless it looks down at him.
float Lift(const Look& look)
{
    const float up = look.rise < 0.0f ? -look.rise * kLiftPerDegree * Clamp((look.room - 0.8f) / 1.4f, 0.0f, 1.0f) : 0.0f;
    return up + Max(1.1f - look.room, 0.0f) * 0.7f * Clamp((25.0f - look.rise - BaseRise(look)) / 25.0f, 0.0f, 1.0f);
}

void Limit(Look& look)
{
    const float base = BaseRise(look);
    look.rise = Clamp(look.rise, kLowest - base, kHighest - base);
    look.yaw = Deg(WrapPiN(Rad(look.yaw)));
}

Vec3f Direction(const Look& look)
{
    const float yaw = Rad(look.yaw), rise = Rad(look.rise + BaseRise(look));
    return Vec3f(sinf(yaw) * cosf(rise), -sinf(rise), cosf(yaw) * cosf(rise));
}

float WantedDistance(const FollowCamera* camera) { return Abs(camera->distanceEasing ? camera->easedDistance : camera->distance); }

// Takes the camera over where it is.
void Begin(FollowCamera* camera)
{
    Look& look = Of(camera);
    look.height = camera->height;
    look.distance = WantedDistance(camera);
    look.yaw = camera->angles.y;
    look.rise = 0.0f;
    look.room = FullLength(look);
    Vec3f way = camera->focus - camera->eye;
    way.y += camera->lift;
    const float length = way.Length();
    if (length > 0.1f && length < 2.0f * look.room) {
        F32 yaw = look.yaw;
        Camera__TryComputeHeadingBetweenXZPoints(&camera->eye, camera->focus.x, camera->focus.z, &yaw);
        look.yaw = yaw;
        look.rise = Deg(Atan2(-way.y, LenXZ(way))) - BaseRise(look);
        look.room = length;
    }
    look.holds = 1;
    Limit(look);
}

// The players go by these.
void TellHeading(FollowCamera* camera)
{
    camera->heading = Of(camera).yaw;
    camera->angles.y = camera->heading;
}

// ---- Walls ----

// Whoever moves about does not push the camera.
int IsInTheWay(FollowCamera* camera, RayHit& hit)
{
    if (FollowCamera__IgnoresHit(camera, hit.actor, &hit)) return 0;
    CActor* actor = hit.actor;
    return !actor || !(IsType(actor, kClass_Avatar) || IsType(actor, kClass_Fighter) || IsType(actor, kClass_Mover) || IsType(actor, kClass_Missile) || IsType(actor, kClass_Pickup));
}

// How far one can go from a point in a direction, at most `length`.
float FreeWay(FollowCamera* camera, const Vec3f& from, const Vec3f& direction, float length)
{
    enum { kTries = 4 };
    CQueryLine line;
    RayHit hit;
    line.Ignore(camera->target);
    line.GetRay().SetMode(kRayNearest);
    float done = 0.0f;
    for (int i = 0; i < kTries && done < length; i++) {
        line.GetRay().SetSegment(from + direction * done, from + direction * length);
        gCollision->pool.Rewind();
        if (!Cast(line, hit)) return length;
        done = Dot(hit.pos - from, direction);
        if (IsInTheWay(camera, hit)) return Clamp(done, 0.0f, length);
        done += 0.05f;
    }
    return length;
}

// The surface of water is a wall for the camera, from both sides.
float FreeOfWater(const Vec3f& from, const Vec3f& direction, float length)
{
    Segment way(from, from + direction * length);
    WaterHit hit;
    if (!Water__CastSegment(gWater, &way, &hit, 0) && Water__CastSegmentPools(gSplashes, &way, &hit.pos, 0) == -1) return length;
    return Clamp(Dot(hit.pos - from, direction), 0.0f, length);
}

// How far away from the player the camera can be. What is as thin as a post does not count: then one of two lines beside the middle one is free.
float FindRoom(FollowCamera* camera, const Vec3f& pivot, const Vec3f& back, float length)
{
    const float water = FreeOfWater(pivot, back, length + kEyeSize) - kEyeSize;
    float room = FreeWay(camera, pivot, back, length + kEyeSize);
    if (room < length + kEyeSize) {
        const Vec3f eye = pivot + back * length;
        const float yaw = Rad(Of(camera).yaw);
        const Vec3f side(cosf(yaw) * 0.4f, 0.0f, -sinf(yaw) * 0.4f);
        for (int i = 0; i < 2; i++) {
            const Vec3f from = i ? pivot + side : pivot - side;
            Vec3f way = eye - from;
            const float far = way.Length();
            way *= 1.0f / far;
            // the player must be able to be there himself, or the line begins behind the wall
            Vec3f aside = from - pivot;
            aside *= 1.0f / 0.4f;
            if (FreeWay(camera, pivot, aside, 0.4f) < 0.4f || FreeWay(camera, from, way, far + kEyeSize) < far + kEyeSize) continue;
            room = length + kEyeSize;
            break;
        }
    }
    return Max(Min(room - kEyeSize, water), Clamp(room - 0.1f, 0.1f, kNearest));
}

float Toward(float from, float to, float most) { return from < to ? Min(from + most, to) : Max(from - most, to); }
}

extern "C" {
void MouseLook__Update()
{
    const int isFree = gTime.mode != Clock::kPaused && !gWorld->hud->messageOpen && gWorld->setup->state == SETUP_LEVEL;
    for (unsigned i = 0; i < 4; i++) {
        Look& look = sLooks[i];
        look.right = look.up = 0.0f;
        CAvatar* avatar = i < gWorld->setup->numPlayers ? gWorld->GetPlayer(i) : 0;
        if (!avatar || !avatar->camera || !isFree) continue;
        const float kRadiansPerUnit = kTwoPI / 65536.0f;
        const float right = (float)gPadLooks[i][0] * kRadiansPerUnit, up = (float)gPadLooks[i][1] * kRadiansPerUnit;
        if (right != 0.0f || up != 0.0f) {
            look.isUsed = 1;
            look.rest = 0.0f;
        } else if (look.isUsed) {
            look.rest += gTime.dt;
            InputDevice* pad = gInput->GetPlayerDevice(i);
            if (pad && Abs(pad->GetAxis(PADAXIS_C_X)) + Abs(pad->GetAxis(PADAXIS_C_Y)) > 0.3f) look.isUsed = 0;
        } else {
            continue;
        }
        CameraStack& cameras = avatar->camera->stack;
        if (cameras.CurrentId() != kFollowCam) {
            look.holds = 0;
            look.right = right;
            look.up = up;
            continue;
        }
        FollowCamera* camera = (FollowCamera*)(Camera*)cameras.cur;
        if (camera->target != avatar) continue;
        if (!WantsCamera(camera)) {
            look.holds = 0;
            continue;
        }
        if (!look.holds) Begin(camera);
        look.right = right;
        look.up = up;
        look.yaw -= Deg(right);
        look.rise -= Deg(up);
        Limit(look);
        TellHeading(camera);
    }
}

float MouseLook__Right(int player) { return sLooks[player & 3].right; }
float MouseLook__Up(int player) { return sLooks[player & 3].up; }

int MouseLook__TurnsView(int player)
{
    CAvatar* avatar = gWorld->GetPlayer(player);
    if (!avatar || !avatar->camera) return 0;
    CameraStack& cameras = avatar->camera->stack;
    int camera = cameras.CurrentId();
    if (gGame->cutscenePlayer->IsRunning()) camera = gGame->cutscenePlayer->flags & CUTSCENE_FOLLOW_CAMERA ? kFollowCam : gGame->cutscenePlayer->oldCameraMode;       // afterwards
    if (camera == kFollowCam) return !IsHeld((FollowCamera*)CameraStack__Find(&cameras, kFollowCam));
    // what he aims, with cameras of their own: the cannon, Jibolba and the telescope
    if (avatar->mode == AVATAR_MODE_MOUNT) {
        const CSimple* mover = AvatarModeMount__GetMover((AvatarModeMount*)(AvatarMode*)avatar->modes[AVATAR_MODE_MOUNT]);
        return mover && mover->actorType == ACTOR_POWERCANNON;
    }
    if (avatar->mode != AVATAR_MODE_ROAM) return 0;
    const AvatarModeRoam& roam = *(AvatarModeRoam*)(AvatarMode*)avatar->modes[AVATAR_MODE_ROAM];
    const AvatarRoamState* state = roam.state;
    return state == &roam.flea || state == &roam.look;
}

int MouseLook__Holds(const FollowCamera* camera)
{
    Look& look = Of(camera);
    if (look.holds && !WantsCamera(camera)) look.holds = 0;         // the actors have begun something since the update
    return look.holds;
}

// In place of the game's own way to move the camera.
void MouseLook__ComputeMatrix(FollowCamera* camera, Mtx44* out)
{
    Look& look = Of(camera);
    const float dt = gTime.dt;
    // What the level wants. A distance that is shorter than the level's, from walls that the other camera has met, grows again.
    if (camera->distanceEasing) {
        const float most = camera->distanceRate * dt;
        camera->easedDistance = Toward(camera->easedDistance, camera->distance, most);
        if (camera->easedDistance == camera->distance) camera->distanceEasing = 0;
    } else if (camera->distance > camera->Distance) {
        camera->distance = Max(camera->distance - 1.6f * dt, camera->Distance);
        camera->nearDistance = camera->distance + 0.7f;
        camera->farDistance = camera->distance + -0.3f;
    }
    look.height = Toward(look.height, camera->height, kHeightRate * dt);
    look.distance = Toward(look.distance, WantedDistance(camera), kDistanceRate * dt);
    Limit(look);

    // The point that it turns around goes with the player as fast as with a camera at its full speed.
    Vec3f focus;
    camera->speed = 20.0f;
    camera->targetSpeed = camera->target->vel.Length();
    FollowCamera__ComputeFocus(camera, &focus, dt, 0);
    FollowCamera__LimitFocusStep(camera, &focus, dt);
    FollowCamera__DropCrumb(camera, &focus);

    Vec3f pivot = focus;
    float lift = Lift(look);
    if (lift > 0.0f) lift = Max(FreeWay(camera, focus, Vec3f(0.0f, 1.0f, 0.0f), lift + kEyeSize) - kEyeSize, 0.0f);
    pivot.y += lift;
    const Vec3f direction = Direction(look), back = -direction;
    const float room = FindRoom(camera, pivot, back, FullLength(look));
    // In at once, or it would be behind the wall for some pictures; out slowly
    look.room = room < look.room ? room : Min(look.room + (1.5f + 3.0f * (room - look.room)) * dt, room);
    Vec3f eye = pivot + back * look.room;

    // Walls beside it push it aside, and the direction of the view stays that of the mouse. Actors do not push it.
    const U32 hidden = camera->flags & kFollowEyeHidden;
    camera->flags |= kFollowEyeHidden;
    Vec3f push;
    if (FollowCamera__FindPushOut(camera, &eye, kEyeSize, 0.0f, &push) == 1) {
        const float length = push.Length();
        if (length > kEyeSize) push *= kEyeSize / length;
        eye += push;
    }
    camera->flags = (camera->flags & ~kFollowEyeHidden) | hidden;

    // The other camera goes on from here when it takes over.
    camera->flags &= ~(kFollowEasing | kFollowPushed | kFollowTurned | kFollowGoalHidden | kFollowEyeHidden | kFollowDetour | kFollowDetourDone | kFollowClose);
    if (GoesByView(camera->target)) camera->flags &= ~(kFollowRecenter | kFollowRecenterLatched);
    camera->blockedTime = 0.0f;
    camera->turn = 0.0f;
    camera->pitch = Rad(Clamp(look.rise, -35.0f, 35.0f));
    camera->lift = lift;
    camera->lastDistance = camera->measuredDistance;
    camera->measuredDistance = -look.room;
    camera->focus = focus;
    camera->eye = eye;
    TellHeading(camera);

    CCameraMgr__UpdateShake(gCameraMgr, &eye);          // it only counts the time, as in FollowCamera::ComputeMatrix
    const Vec3f at = eye + direction, up(0.0f, 1.0f, 0.0f);
    Mtx44__LookAt(&eye, &at, &up, out);
}

// The camera was put behind the player.
void MouseLook__OnReset(FollowCamera* camera)
{
    Look& look = Of(camera);
    if (!look.isUsed) return;
    look.height = camera->height;
    look.distance = WantedDistance(camera);
    look.yaw = camera->angles.y;
    look.rise = 0.0f;
    look.room = FullLength(look);
    look.rest = kReturnsAfter;
    look.holds = 1;
    TellHeading(camera);
}

// Only for the picture in between: nothing of the game goes by it. A turn counts if the same camera already belonged to the player in the last picture.
void MouseLook__TellBetween(const Mtx44* view)
{
    static struct { int camera, isFree; } sBefore[4];
    float turned = 0.0f, distance = 0.0f;
    for (unsigned i = 0; gWorld && i < gWorld->setup->numPlayers && i < 4; i++) {
        CAvatar* avatar = gWorld->GetPlayer(i);
        if (!avatar || !avatar->camera || &avatar->camera->view != view) continue;
        CameraStack& cameras = avatar->camera->stack;
        const int camera = cameras.CurrentId();
        const int isFree = camera == kFollowCam ? !IsTaken((FollowCamera*)(Camera*)cameras.cur) : !gGame->cutscenePlayer->IsRunning();
        if (isFree && sBefore[i].isFree && sBefore[i].camera == camera) {
            const Look& look = sLooks[i];
            turned = Deg(sqrtf(look.right * look.right + look.up * look.up));
            distance = camera == kFollowCam ? look.room : camera == kLinkCam ? 5.0f : 0.0f;
        }
        sBefore[i].camera = camera;
        sBefore[i].isFree = isFree;
    }
    Between__Turned(turned, distance);
}
}
