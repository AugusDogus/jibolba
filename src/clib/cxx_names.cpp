// Member functions whose bodies are C functions (config/G2FE78/cxx_names.tsv joins the two for the console).
#include "game/functions.h"
#include "game/avatar.h"
#include "game/avatar_modes.h"
#include "game/collision.h"
#include "game/events.h"
#include "game/model.h"
#include "game/camera.h"
#include "game/functor.h"
#include "game/chain.h"
#include "game/inline/chain.h"

extern "C" View* View__ctor(View* self);
EventNameRegistry::EventNameRegistry() { EventNameRegistry__Construct(this); }
LineToTerrain::LineToTerrain() {}
ObbShape::ObbShape(Mtx33* rot, Vec3f* pos, const Aabb* bounds) { OrientedBox__Construct(this, rot, pos, bounds); }
View::View() { View__ctor(this); }
WaterVertices::WaterVertices() { VertexBufferRef__ctor(this); }
WaterVertices::~WaterVertices() { VertexBufferRef__dtor(this, 0); }
struct ClothBuffer : VertexBufferRef { ClothBuffer(); ~ClothBuffer(); };     // as in cloth.cpp
ClothBuffer::ClothBuffer() { VertexBufferRef__ctor(this); }
ClothBuffer::~ClothBuffer() { VertexBufferRef__dtor(this, 0); }
void AvatarModeRoam::Hit(const Vec3f& pos, const Vec3f& dir, float speed, float damage, int kind, int a, S32* result)
{
    AvatarModeRoam__Hit(this, &pos, &dir, speed, damage, kind, a, result);
}
void Functor::Call() {}
void StickFunctor::Call(F32, F32) {}
void ScriptMethod::Call(int) {}

// Functions that some units see as inline and others only declare. The console had a copy in one of the units; here they are made on purpose.
#include "game/inline/collision_pairs.h"
#include "game/inline/matrix_copy.h"
#include "game/inline/octree.h"
#include "game/inline/script_actor.h"
extern void* const gInlineCopies[];
void* const gInlineCopies[] = {
    (void*)Mtx44__Copy2, (void*)Triangle__EdgeSign, (void*)Triangle__IsInsideFromEdgeSigns, (void*)ts_GetActor
};
OctreePath* OctreePath__Copy(void* at);
OctreePath* OctreePath__Copy(void* at) { return new OctreePath; }
#include "game/inline/clock.h"
extern void (DynamicBoneChain::*const gInlineMember2)();
void (DynamicBoneChain::*const gInlineMember2)() = &DynamicBoneChain::ClearForces;
extern __typeof__(&Clock::Tick) const gInlineMember3;
__typeof__(&Clock::Tick) const gInlineMember3 = &Clock::Tick;
extern void (DynamicBoneChain::*const gInlineMember)(Colliders*);
void (DynamicBoneChain::*const gInlineMember)(Colliders*) = &DynamicBoneChain::CollideAllWithBoxes;
