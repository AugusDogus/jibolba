// Particles at the sides of a wider picture, for the host only.
//
// The game lets a particle live, and an emitter emit, only while a 4:3 picture shows it. That is part of its course: each particle takes random numbers and a
// place in the pool, and some fall into the water and make waves that push Tak's boat. So the game's own particles go on in this way whatever the picture is.
// What only a wider picture shows are side particles. They have places in the pools, random numbers and serial numbers of their own, and leave the water alone.
//   - An emitter that only the wider picture shows emits in a side turn, after the game has treated it as unseen.
//   - A particle that leaves the 4:3 picture is taken over as a side particle before the game frees it.
// Included by the unit of the models, in front of the other files of the particles.
#include "game/camera.h"
#include "game/gfx.h"
#include "game/particle.h"
#include "game/scene.h"

enum {
    kSideParticles = 1000, kSideEmitters = 200,     // places behind those of the game
    kMostEmitters = 1024
};
// Bits that the game does not use
enum {
    kParticleSide = 0x4000000,
    kParticleDrawn = 0x8000000,                     // the picture shows it, kParticleSeen: a 4:3 picture would
    kParticleOwned = 0x10000000,                    // of Particle__SpawnOwned: its owner makes another one when it is gone
    kEmitterSide = 0x200000                         // it follows a side particle
};

static int sideTurn;                                // a side particle or emitter is at work: what it makes becomes one too
static S32 sideSeed;
static U16 sideSerial;
static IntrusiveList freeSideParticles;
static SList freeSideEmitters;

// How far an emitter of the game has come with what it emits at the sides.
struct SideEmission {
    U32 id;                                         // of the emitter, 0 while it does not emit there
    F32 timer, lastTimer;
    Vec3f prev, last;
};
static SideEmission sideEmissions[kMostEmitters];
static Emitter sideSaved;                           // the emitter as the game left it, during its side turn

static inline int IsWide() { return WIDENING != 1.0f; }

static void SideParticles__Init(ParticleMgr* mgr)
{
    IntrusiveList__Init(&freeSideParticles, OFFSET_IN(Particle, next), OFFSET_IN(Particle, prev));
    IntrusiveList__LinkArray(&freeSideParticles, mgr->particles + mgr->particleCount, kSideParticles, sizeof(Particle));
    SList__Init(&freeSideEmitters, OFFSET_IN(Emitter, next));
    SList__LinkArray(&freeSideEmitters, mgr->emitters + mgr->emitterCount, kSideEmitters, sizeof(Emitter));
    memset(sideEmissions, 0, sizeof(sideEmissions));
    sideTurn = 0;
}

// The free lists to which a particle or emitter belongs.
static inline IntrusiveList* FreeList(const Particle* p)
{
    return p - gParticleSystem.particles < gParticleSystem.particleCount ? &gParticleSystem.freeParticles : &freeSideParticles;
}
static inline SList* FreeList(const Emitter* e)
{
    return e - gParticleSystem.emitters < gParticleSystem.emitterCount ? &gParticleSystem.freeEmitters : &freeSideEmitters;
}

// Whether the picture shows the sphere, in any view.
static int IsDrawn(const Sphere* s)
{
    for (Scene* scene = gSceneMgr.used.head; scene; scene = scene->next)
        if (Frustum__TestSphereIn(scene->view.PictureFrustum(), s, 0)) return 1;
    return 0;
}

// For an emitter of the game that a 4:3 picture does not show, after the game has reset it: 1 if a wider one does. Its side turn then begins.
static int SideParticles__BeginEmission(Emitter* e, const Sphere* bounds, float dt)
{
    int index = e - gParticleSystem.emitters;
    if (!IsWide() || sideTurn || index >= kMostEmitters) return 0;
    SideEmission* side = &sideEmissions[index];
    // The box of the weather lies around the camera. An emitter that emits once waits until the game sees it.
    if (e->Type() == kEmitterBox || (e->flags & kEmitterOnce) || !IsDrawn(bounds)) {
        side->id = 0;
        return 0;
    }
    sideSaved = *e;
    if (side->id == e->id && e->timer < 1.695e38f) {
        e->timer = MinN(side->timer - dt, e->interval);
        e->lastTimer = side->lastTimer;
        e->prev = side->prev;
        e->last = side->last;
        e->flags &= ~kEmitterRestart;
    }
    side->id = e->id;
    return sideTurn = 1;
}

static void SideParticles__EndEmission(Emitter* e)
{
    SideEmission* side = &sideEmissions[e - gParticleSystem.emitters];
    side->timer = e->timer;
    side->lastTimer = e->lastTimer;
    side->prev = e->prev;
    side->last = e->last;
    *e = sideSaved;
    sideTurn = 0;
}

// A pointer into the object `from` becomes one to the same place in its copy.
template <class T, class Object> static void MovePointer(T*& pointer, const Object* from, const Object* to)
{
    PointerBits offset = (PointerBits)pointer - (PointerBits)from;
    if (offset >= 0 && offset < (PointerBits)sizeof(Object)) pointer = (T*)((PointerBits)to + offset);
}

static U32 CopyChild(const Particle* p, Particle* copy)
{
    Emitter* e = gParticleSystem.GetEmitter(p->child);
    if (!p->child || e->id != p->child) return 0;
    Emitter* child = Emitter__AllocEntry(e->group);
    if (!child) return 0;
    U32 id = child->id;
    Emitter* next = child->next;
    *child = *e;
    child->id = id;
    child->next = next;
    child->flags |= kEmitterSide;
    if (child->flags & kEmitterOwnsPlanes) {
        child->flags &= ~kEmitterOwnsPlanes;
        child->planes = 0;
    }
    child->particle = copy;
    const Vec3f** places[] = { &child->anchor, &child->vel, &child->aim, &child->target, &child->axis };
    for (int i = 0; i < 5; i++) {
        MovePointer(*places[i], p, copy);
        MovePointer(*places[i], (const Emitter*)e, (const Emitter*)child);
    }
    MovePointer(child->alpha, (const Emitter*)e, (const Emitter*)child);
    MovePointer(child->color, (const Emitter*)e, (const Emitter*)child);
    return id;
}

// Before the game frees a particle that it did not see: makes a side particle of it if the picture showed it.
static void SideParticles__TakeOver(const Particle* p)
{
    if (!IsWide() || !(p->flags & kParticleDrawn) || (p->flags & (kParticleSide | kParticleOwned)) || !freeSideParticles.head) return;
    sideTurn = 1;
    Particle* copy = Particle__AllocEntry(p->library);
    U32 id = copy->id;
    IntrusiveList__Remove(&gParticleSystem.delayed[p->library], copy);
    *copy = *p;
    copy->id = id;
    copy->flags |= kParticleSide;
    copy->child = CopyChild(p, copy);
    IntrusiveList__PushFront(&gParticleSystem.active[p->library], copy);
    sideTurn = 0;
}
