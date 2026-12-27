// CEnemy in a saved game, its collision box, and the order of the enemy kinds as targets.
#include "game/functions.h"
#include "game/actor_mgr.h"
#include "game/enemy.h"
#include "port/save_order.h"

// CEnemy::height without a height: the center of the box stays where it is.
#define NO_HEIGHT -100.0f

// Parts of CEnemy that are saved as a whole. Three of them have pointers, which the port replaces, so that
// a record has the layout of the console everywhere.
#if __GNUC__ >= 3
struct EnemySettings {              // 0x824
    S32 words[28];                  // kind to respawnTime
    S32 gunkHits;                   // 0x70
    S32 phasingState;               // 0x74
    U32 helpers[3];                 // 0x78, 0 like all numbers of objects that are not saved
    char patrolPath[0x34];          // 0x84
    S32 effects[2];                 // 0xB8
    S32 clubTrail;                  // 0xC0
    U32 loopSounds[2];              // 0xC4
    U32 eagle;                      // 0xCC
    F32 swing[4];                   // 0xD0, swingPitch to swingRollRate
    S32 holding;                    // 0xE0
};
struct EnemyStateBlock {            // 0x928
    S32 words[9];                   // state to stateValue
    U32 partnerKey;                 // 0x24, KeyOf; an address in the files of the console
    S32 rest[10];                   // 0x28, stateTime to stateFlags
};
struct EnemyHitBlock {              // 0xA38
    U32 byKey;                      // the same of hit.by
    S32 rest[15];                   // 0x04, hit.byAvatar to hit.point
};
#else
struct EnemySettings {              // 0x824
    S32 kind;
    S32 idleBehavior;
    S32 alertType;
    F32 health;                     // 0x0C
    S32 levelSettings[24];          // 0x10, alertDist to respawnTime
    S32 gunkHits;                   // 0x70
    S32 phasingState;               // 0x74
    GP(CEnemy) helpers[3];          // 0x78
    char patrolPath[0x34];          // 0x84
    S32 effects[2];                 // 0xB8
    S32 clubTrail;                  // 0xC0
    GP(VoiceHandle) loopSounds[2];  // 0xC4
    GP(CActor) eagle;               // 0xCC
    F32 swing[4];                   // 0xD0, swingPitch to swingRollRate
    S32 holding;                    // 0xE0
};
struct EnemyStateBlock { S32 words[20]; };      // 0x928, state to stateFlags
struct EnemyHitBlock { S32 words[16]; };        // 0xA38, hit
#endif
struct EnemyAimBlock { S32 words[6]; };         // 0x978, aim to aimDistSq
struct EnemyMoveBlock { S32 words[6]; };        // 0xA20, moveOn to turnTime
HOST_SIZE_CHECK(EnemySettings, 0xE4);
HOST_SIZE_CHECK(EnemyStateBlock, 0x50);
HOST_SIZE_CHECK(EnemyHitBlock, 0x40);

// Saved part of an enemy, before the part of CFighter.
struct EnemyRecord {
    F32 flightStart;
    EnemySettings settings;         // 0x004
    EnemyStateBlock state;          // 0x0E8
    EnemyAimBlock aim;              // 0x138
    EnemyMoveBlock move;            // 0x150
    EnemyHitBlock hit;              // 0x168
    Vec3f home;                     // 0x1A8
    Vec3f startPos;                 // 0x1B4
    F32 height;                     // 0x1C0
    Vec3f halfSize;                 // 0x1C4
    S32 namedPoint;                 // 0x1D0
    S32 keepMoving;
    char happySpawner[0x38];        // 0x1D8
};
HOST_SIZE_CHECK(EnemyRecord, 0x210);

// These two are not the same to the compiler.
static inline void SetObbCenter(CSimple* actor, const Vec3f& center) { actor->obbCenter = center; }
static inline void MoveObbCenter(CSimple* actor) { actor->obbCenter = actor->obbCenterLocal * actor->rot + actor->pos; }

#if __GNUC__ >= 3
// Copies the members from `first` to `last`, all of them words, to or from an array of a record. An array of another size does not compile.
template <int size, int wanted> struct SameSize;
template <int size> struct SameSize<size, size> {};
#define COPY_WORDS(first, last, words)                                                              \
    {                                                                                               \
        SameSize<OFFSET_IN(CEnemy, last) + 4 - OFFSET_IN(CEnemy, first), sizeof(words)> check;      \
        if (save) memcpy(words, &self->first, sizeof(words));                                       \
        else memcpy(&self->first, words, sizeof(words));                                            \
    }

// The number of an actor in a save, as an address in the first 4 MB of the console's memory: the console has an address here and would follow it, and it can read there.
// Its own addresses of actors begin above that, so none of them is taken for a number. 0 if the actor is gone: `partner` and hit.by may outlive it.
enum { kKeyInFile = 0x80000000u, kMostKeys = 0x400000 };
static U32 KeyOf(const CActor* actor)
{
    for (ActorListNode* n = gActorMgr->all.Next(0); n; n = gActorMgr->all.Next(n))
        if (n->actor == actor) return (actor->saveKey & SAVE_GAME_NUMBER_MASK) < kMostKeys ? kKeyInFile | (actor->saveKey & SAVE_GAME_NUMBER_MASK) : 0;
    return 0;
}
static CActor* ActorOf(U32 key)
{
    if (key <= kKeyInFile || key - kKeyInFile >= kMostKeys) return 0;
    for (ActorListNode* n = gActorMgr->all.Next(0); n; n = gActorMgr->all.Next(n))
        if ((n->actor->saveKey & SAVE_GAME_NUMBER_MASK) == key - kKeyInFile) return n->actor;
    return 0;
}

// The parts with pointers. What holds on to an effect or a sound is not saved.
static void CopyBlocks(CEnemy* self, EnemyRecord* record, int save)
{
    EnemySettings& settings = record->settings;
    COPY_WORDS(kind, respawnTime, settings.words)
    COPY_WORDS(patrolPath, patrolPath[0x30], settings.patrolPath)
    COPY_WORDS(swingPitch, swingRollRate, settings.swing)
    COPY_WORDS(state, stateValue, record->state.words)
    COPY_WORDS(stateTime, stateFlags, record->state.rest)
    COPY_WORDS(hit.byAvatar, hit.point.z, record->hit.rest)
    COPY_WORDS(aim, aimDistSq, record->aim.words)
    COPY_WORDS(moveOn, turnTime, record->move.words)
    int bound = self->state == ENEMY_STATE_BOUND;       // then partner is an effect
    if (save) {
        record->state.partnerKey = bound ? 0 : KeyOf(self->partner);
        record->hit.byKey = KeyOf(self->hit.by);
        settings.phasingState = self->phasingState;
        return;
    }
    self->gunkHits = settings.gunkHits;
    self->phasingState = settings.phasingState;
    self->partner = bound ? 0 : (CEnemy*)ActorOf(record->state.partnerKey);
    self->hit.by = ActorOf(record->hit.byKey);
    for (int i = 0; i < 3; i++) self->helpers[i] = 0;
    for (int i = 0; i < 2; i++) {
        self->effects[i] = 0;
        self->loopSounds[i] = 0;
    }
    self->clubTrail = 0;
    self->eagle = 0;
    self->holding = 0;
}

// These states use their partner without a test. The console goes on with the address from the file, whatever lies there now.
static bool MissesPartner(const CEnemy* self)
{
    if (self->partner) return false;
    switch (self->state) {
    case ENEMY_STATE_HELP_PARTNER: case ENEMY_STATE_CAST: case ENEMY_STATE_ATTACK_ACTOR: case ENEMY_STATE_MERV: return true;
    }
    return false;
}
#endif

extern "C" int CEnemy__GetRecordSize(CEnemy* self) { return sizeof(EnemyRecord); }

int CEnemy::GetSaveSize() { return CEnemy__GetRecordSize(this) + CFighter::GetSaveSize(); }

// Effects, sounds and helpers are not saved. After loading, a warrior gets its collision volumes again, a half transparent or
// invisible enemy its look, and a warrior that picks up a grunt, or a grunt that climbs or rides on one, starts
// again as idle.
int CEnemy::SaveRestore(void* data, int save)
{
    EnemyRecord* record = (EnemyRecord*)data;
    SAVE_ORDER(EnemyRecord, data);
    if (save) {
        record->flightStart = flightStart;
#if __GNUC__ >= 3
        CopyBlocks(this, record, save);
#else
        record->settings = (EnemySettings&)kind;
#endif
        record->settings.holding = 0;
        record->settings.effects[0] = 0;
        record->settings.effects[1] = 0;
        record->settings.loopSounds[0] = 0;
        record->settings.loopSounds[1] = 0;
        record->settings.clubTrail = 0;
        record->settings.eagle = 0;
        if (kind == ENEMY_HAPPY) record->settings.gunkHits = gunkHits;
        else record->settings.gunkHits = 0;
        for (int i = 0; i < 3; i++) record->settings.helpers[i] = 0;
#if __GNUC__ < 3
        record->hit = (EnemyHitBlock&)hit;
        record->move = (EnemyMoveBlock&)moveOn;
        record->state = (EnemyStateBlock&)state;
        record->aim = (EnemyAimBlock&)aim;
#endif
        record->home = home;
        record->startPos = startPos;
        record->namedPoint = namedPoint;
        record->keepMoving = keepMoving;
        record->height = height;
        record->halfSize = halfSize;
        strcpy(record->happySpawner, happySpawner);
    } else {
        flightStart = record->flightStart;
#if __GNUC__ >= 3
        CopyBlocks(this, record, save);
#else
        (EnemySettings&)kind = record->settings;
        (EnemyHitBlock&)hit = record->hit;
        (EnemyMoveBlock&)moveOn = record->move;
        (EnemyStateBlock&)state = record->state;
        (EnemyAimBlock&)aim = record->aim;
#endif
        home = record->home;
        startPos = record->startPos;
        namedPoint = record->namedPoint;
        keepMoving = record->keepMoving;
        height = record->height;
        CEnemy__SetBoxFromVector(this, &record->halfSize, height);
        strcpy(happySpawner, record->happySpawner);
        if (kind == ENEMY_WARRIOR) {
            CProtagonist__CreateVolumes(this, 9);
            CProtagonist__AddBoneVolumeByName(this, "thighright");
            CProtagonist__AddBoneVolumeByName(this, "thighleft");
            CProtagonist__AddBoneVolumeByName(this, "bicepright");
            CProtagonist__AddBoneVolumeByName(this, "handright");
            CProtagonist__AddBoneVolumeByName(this, "bicepleft");
            CProtagonist__AddBoneVolumeByName(this, "handleft");
            CProtagonist__AddBoneVolumeByName(this, "head");
            CProtagonist__AddBoneVolumeByName(this, "spine1");
            CProtagonist__AddBoneVolumeByName(this, "club3");
            CProtagonist__EndVolumes(this);
            Vec3f scale;
            scale.Set(0.5f, 0.5f, 0.5f);
            CProtagonist__ScaleBoneVolume(this, "head", scale);
            scale.Set(0.25f, 0.25f, 0.25f);
            CProtagonist__ScaleBoneVolume(this, "club3", scale);
            SetUseVolumes(1);
        }
        if (phasingState == ENEMY_INVISIBLE) {
            CSimple__SetAlpha(this, 0.0f);
            if (Cast__IsProtagonist(this)) CProtagonist__DisableCollision(this);
            if (kind == ENEMY_ANGLER && CActor__CountDreamManaNear(this, 6.0f) <= 9) CEnemy__DropDreamMana(this);
            if (kind == ENEMY_SPIDER_ANG && CActor__CountDreamManaNear(this, 6.0f) <= 4) CEnemy__DropDreamMana(this);
        } else if (phasingState == ENEMY_HALF) {
            CSimple__SetAlpha(this, 0.35f);
            Instance__SetHolographic((Instance*)ts, 1);
            if (!Cast__IsProtagonist(this)) CProtagonist__EnableCollision(this);
        }
    }
    CFighter::SaveRestore((char*)record + CEnemy__GetRecordSize(this), save);
    if (!save) {
        if (kind == ENEMY_GRUNT && (State(this) == ENEMY_STATE_SPECIAL || State(this) == ENEMY_STATE_SPECIAL_END)) {
            CEnemy__SetBox(this, 0.5f, 0.8f, 0.5f, NO_HEIGHT);
            gravity = -9.81f;
            health = 1.2f;
            CActor::pos = home;
            CEnemy__SetState(this, ENEMY_STATE_IDLE);
        } else if (kind == ENEMY_WARRIOR && state == ENEMY_STATE_SPECIAL) {
            CEnemy__SetState(this, ENEMY_STATE_IDLE);
        }
#if __GNUC__ >= 3
        if (MissesPartner(this)) {
            stateLocked = 0;
            CEnemy__SetState(this, ENEMY_STATE_IDLE);
        }
#endif
    }
    return CEnemy::GetSaveSize();
}

extern "C" {
// Whether an enemy is a better target than another one, by their kinds. Either can be 0.
int CEnemy__IsBetterTarget(CEnemy* enemy, CEnemy* other)
{
    if (!enemy) return 0;
    if (!other) return 1;
    int rank = EnemyKind__GetTargetRank(enemy->kind);
    return rank > EnemyKind__GetTargetRank(other->kind);
}

// Sets the half size of the collision box and the height of its center above the origin of the enemy.
void CEnemy__SetBox(CEnemy* self, float x, float y, float z, float height)
{
    Vec3f center(0.0f, height, 0.0f);
    self->halfSize.Set(x, y, z);
    self->height = height;
    CSimple__SetBoxSize(self, x, y, z);
    if (height != NO_HEIGHT) {
        self->obbCenterLocal = center;
        SetObbCenter(self, self->obbCenterLocal * self->rot + self->CActor::pos);
    }
}

// The same with a vector; a size of zero changes nothing.
void CEnemy__SetBoxFromVector(CEnemy* self, const Vec3f* halfSize, float height)
{
    Vec3f center;
    ZeroVec(center);
    SetY(center, height);
    if (halfSize->Length() <= 0.0f) return;
    self->halfSize = *halfSize;
    self->height = height;
    CSimple__SetBoxSize(self, halfSize->x, halfSize->y, halfSize->z);
    if (height == NO_HEIGHT) return;
    self->obbCenterLocal = center;
    MoveObbCenter(self);
}

// Rank of an enemy kind as a target, -1 for no enemy.
int EnemyKind__GetTargetRank(int kind)
{
    switch (kind) {
    case ENEMY_HAPPY: return 0;
    case ENEMY_PUFFER: return 1;
    case ENEMY_GRUNT: return 2;
    case ENEMY_IMP: return 3;
    case ENEMY_SHAMAN: return 4;
    case ENEMY_STALKER: return 5;
    case ENEMY_ANGLER: return 6;
    case ENEMY_OCTOPUS: return 7;
    case ENEMY_SPAWNER: return 8;
    case ENEMY_SPIDER: return 9;
    case ENEMY_SPIDER_ANG: return 10;
    case ENEMY_WARRIOR: return 11;
    }
    return -1;
}
}
