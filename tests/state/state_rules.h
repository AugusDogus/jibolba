// What the declarations of the classes do not say and the walk has to know. Names of classes are patterns.
#pragma once
#include "port/types.h"

// Pointers to more room than is in use: how many elements count. `count` is a member of the class, or of the object that another member points to.
struct CountRule { const char* type; const char* pointer; const char* count; int add; };
static const CountRule kCounts[] = {
    { "Array<*", "data", "count", 0 },
    { "PooledArray<*", "data", "count", 0 },
    { "ts_Thread", "stack", "sp", 1 },
    { "ts_Thread", "stackTypes", "sp", 1 },
    { "ts_Thread", "callStack", "callSp", 1 },
    { "ts_Thread", "natives", "script.importCount", 0 },
    { "ts_Thread", "nativeArgs", "script.importCount", 0 },
    { "ts_Thread", "vars", "script.varCount", 0 },
    { "ts_Thread", "varTypes", "script.varCount", 0 },
    { "ParticleMgr", "order", "orderCount", 0 },
};

// Members that are not followed: records that nobody uses hold what was in them before, and the ones in use are reached from their users.
// Their classes, and those of every NodePool, only come one by one: a pointer to the first record of a block does not stand for the whole block.
struct SkipRule { const char* type; const char* member; };
static const SkipRule kSkipped[] = {
    { "NodePool<*", "head" }, { "NodePool<*", "blocks" }, { "*Mgr", "free*" }, { "*Pool", "free" }, { "SceneLights", "free" }, { "CutscenePlayer", "free" },
    { "Database", "free*" }, { "MemHeap", "freeList" }, { "SoundDriverGcn", "freeNodes" },
    { "*Mgr", "records" }, { "*Pool", "records" }, { "SceneLights", "records" }, { "EffectHandleMgr", "entries" }, { "SwooshMgr", "streaks" }, { "WindMgr", "entries" },
    { "ParticleMgr", "particles" }, { "ParticleMgr", "emitters" }, { "ParticleMgr", "requests" }, { "SceneMgr", "nodes" }, { "TextureMgr", "sets" },
    { "Database", "objectPool" }, { "Database", "recordPool" },
};

// Pointers of which only the place is compared: char* to things that are no text, and what follows.
struct OpaqueRule { const char* type; const char* member; };
static const OpaqueRule kOpaque[] = {
    { "ts_Thread", "state" }, { "DatabaseRecord", "data" }, { "TexBind", "lists" }, { "VertexBuffer", "data" }, { "FrameBlock", "data" }, { "*List", "head" }, { "*List", "tail" },
    // what is drawn in this picture, another list each time: no way to find out which objects belong together
    { "SceneNode", "nextInBucket" }, { "SceneMgr", "slices" }, { "SceneMgr", "buckets" }, { "SceneMgr", "reservedSlices" },
};

// Lists whose head and tail are char*: the class of the elements. `keys` as below, or 0.
struct ListRule { const char* type; const char* member; const char* element; const char* keys; };
static const ListRule kLists[] = {
    { "EffectHandleMgr", "used", "EffectHandle", 0 }, { "SwooshMgr", "used", "SwooshStreak", "library,insetStart,insetEnd" }, { "WindMgr", "used", "ForceEntry", 0 },
    { "ParticleMgr", "active", "Particle", 0 }, { "ParticleMgr", "delayed", "Particle", 0 }, { "ParticleMgr", "usedEmitters", "Emitter", "library,effect,last.x,last.z" },
    { "ParticleMgr", "usedRequests", "ParticleSpawnRequest", 0 },
};

// Lists in which one side may have an element more. Those that agree in all `keys` belong together (members, also behind pointers); of the others it is only
// said that they are there. Without this rule one element more would shift everything behind it.
struct AlignRule { const char* type; const char* head; const char* keys; };
static const AlignRule kAligned[] = {
    { "AttacherMgr::List", "head", "owner.serial,flags,local.x,local.y,local.z" },
    { "List<GroundShadow>", "head", "pos.x,pos.z,scale.x" },
    { "SceneNode", "child", "(0).instance.info.name" },
};

// Unions whose member in use another member of the class tells: the first rule with (flags & mask) == value. Without one, the member that agrees is taken.
struct UnionRule { const char* type; const char* member; const char* flags; U32 mask, value; const char* use; };
static const UnionRule kUnions[] = {
    { "SceneNode", "(0)", "flags", 3, 1, "bounds" }, { "SceneNode", "(0)", "flags", 0, 0, "instance" },
    { "Instance", "(0)", "state", 0x20, 0x20, "effect" }, { "Instance", "(0)", "flags", 0x4, 0x4, "lods" }, { "Instance", "(0)", "flags", 0, 0, "model" },
    { "Attacher", "(1)", "flags", 0xF, 1, "instance" }, { "Attacher", "(1)", "flags", 0xF, 2, "emitter" }, { "Attacher", "(1)", "flags", 0xF, 4, "wind" }, { "Attacher", "(1)", "flags", 0xF, 8, "actor" },
};
