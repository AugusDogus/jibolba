// Poses of the actors at the sides of a wider picture, for the host only.
//
// The game moves the bones of an actor only while a 4:3 picture shows it, and other things follow: the volumes that are hit lie on the bones. So the bones stay
// as the game leaves them, whatever the picture is. An actor that only the wider picture shows (InstanceInfo::sideFrame) gets a pose of its own here, made from
// its animations, which RenderInstance__Draw puts in the place of the bones while it draws. Hair and tails keep their last shape in it.
#include "game/functions.h"
#include "game/animation.h"
#include "game/model.h"
#include "game/scene.h"
#include <stdlib.h>
#include <string.h>

namespace {
struct SidePose {
    const Skeleton* skeleton;
    Bone* bones;            // copies of the skeleton's, and of which animation each group of them is bound to
    BoneGroup* groups;
    int count, groupCount;
    int frame;              // in which it was moved last
};
enum { kSidePoses = 64 };
SidePose sidePoses[kSidePoses];

SidePose* Find(const Skeleton* skeleton)
{
    for (int i = 0; i < kSidePoses; i++) if (sidePoses[i].skeleton == skeleton) return &sidePoses[i];
    return 0;
}

template <class T> void Exchange(T* a, T* b, int count)
{
    for (int i = 0; i < count; i++) {
        T t = a[i];
        a[i] = b[i];
        b[i] = t;
    }
}

// The bones of a skeleton change places with those of the pose: their contents, because they point to each other.
void Exchange(Skeleton* skeleton, SidePose* pose)
{
    Exchange((Bone*)skeleton->bones, pose->bones, pose->count);
    Exchange((BoneGroup*)skeleton->groups, pose->groups, pose->groupCount);
}

void Move(AnimMixer* mixer, int ticks, int first)
{
    Skeleton* skeleton = mixer->pose->skeleton;
    AnimPoseChannel* channels = mixer->pose->channels;
    for (unsigned i = 0; i < mixer->pose->channelCount; i++) {
        if (channels[i].func != AnimPlayer__Apply || !channels[i].player || !channels[i].player->current) continue;
        AnimPlayer player = *channels[i].player;
        if (first) player.flags = (player.flags | kAnimFirst) & ~kAnimBlending;
        AnimPlayer__Apply(channels[i].arg, skeleton, i, &player, ticks);
    }
    for (unsigned i = 0; i < mixer->count; i++) {       // those that lie over the others
        AnimMixerEntry& entry = mixer->entries[i];
        if (entry.func != AnimPlayer__Apply || !entry.player || !entry.player->current || !(entry.player->flags & kAnimFixedBlend)) continue;
        AnimPlayer player = *entry.player;
        for (unsigned g = 0; g < mixer->groupCount && g < 32; g++)
            if (entry.groupMask & (1u << g)) AnimPlayer__Apply(entry.arg, skeleton, g, &player, ticks);
    }
    Skeleton__UpdateTransforms(skeleton);
}
}

extern "C" {
void SidePose__Drop(const Skeleton* skeleton);

// Makes the pose for the next picture, after the game has moved the animations on.
void SidePose__Update(AnimMixer* mixer, int ticks)
{
    Skeleton* skeleton = mixer->pose->skeleton;
    if (!skeleton->bones) return;
    SidePose* pose = Find(skeleton);
    int first = !pose || pose->count != skeleton->boneCount || pose->groupCount != skeleton->groupCount;
    if (!pose) {
        pose = &sidePoses[0];
        for (int i = 1; i < kSidePoses; i++) if (sidePoses[i].frame < pose->frame) pose = &sidePoses[i];
        if (pose->skeleton && pose->frame >= gSceneMgr.frame - 1) return;       // all are in use: this actor stands still
    }
    if (first) {
        SidePose__Drop(pose->skeleton);
        Bone* bones = (Bone*)realloc(pose->bones, skeleton->boneCount * sizeof(Bone));
        if (!bones) return;
        pose->bones = bones;
        BoneGroup* groups = (BoneGroup*)realloc(pose->groups, skeleton->groupCount * sizeof(BoneGroup));
        if (!groups) return;
        pose->groups = groups;
        memcpy((void*)bones, (const void*)skeleton->bones, skeleton->boneCount * sizeof(Bone));
        memcpy(groups, (const void*)skeleton->groups, skeleton->groupCount * sizeof(BoneGroup));
        pose->skeleton = skeleton;
        pose->count = skeleton->boneCount;
        pose->groupCount = skeleton->groupCount;
    }
    pose->frame = gSceneMgr.frame;
    int dirty = skeleton->dirty;
    Exchange(skeleton, pose);
    Move(mixer, ticks, first);
    Exchange(skeleton, pose);
    skeleton->dirty = dirty;
}

// The game has moved the bones itself or takes them away.
void SidePose__Drop(const Skeleton* skeleton)
{
    if (SidePose* pose = Find(skeleton)) {
        pose->skeleton = 0;
        pose->frame = -1;
    }
}

// Puts the pose in the place of the bones, and with a second call back again. 0 if there is none.
int SidePose__Exchange(Skeleton* skeleton)
{
    SidePose* pose = Find(skeleton);
    if (!pose || pose->count != skeleton->boneCount || pose->groupCount != skeleton->groupCount) return 0;
    Exchange(skeleton, pose);
    return 1;
}
}
