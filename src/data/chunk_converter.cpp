// One converter for each kind of chunk: from the bytes on the disc to the structures of this computer (port/chunk_converter.h).
#include "port/chunk_converter.h"
#include "port/file_layout.h"
#include "game/animation.h"
#include "game/chain.h"
#include "game/collision.h"
#include "game/collision_mgr.h"
#include "game/effect.h"
#include "game/functions.h"
#include "game/light.h"
#include "game/model.h"
#include "game/particle.h"
#include "game/path.h"
#include "game/scene.h"
#include "game/script.h"
#include "game/sound.h"
#include "game/texture.h"
#include "game/gfx.h"
#include "game/water.h"
#include <map>
#include <vector>
#include <algorithm>

#include "file_layouts.inc"
#undef LAYOUT
#undef MEMBER
#undef POINTER
#define LAYOUT(T, size, members) const FileMember FileLayout<T>::kMembers[] = { members { 0, 0, 0, 0, 0, 0 } };
#define MEMBER(at, member, size, count) { #member, at, offsetof(Record, member), size, sizeof(((Record*)0)->member), count },
#define POINTER(at, member, count) { #member, at, offsetof(Record, member), 4, sizeof(void*), count },
#include "file_layouts.inc"

void (*gChunkConverted)(DatabaseChunk* chunk, const char* data, const ChunkRun* runs, int count);


namespace {
// Reads a chunk and builds the new block. A place in the block is an offset from its start: the block grows while it is written.
class Writer {
public:
    Writer(const char* data, U32 size, bool bigEndian) : in((const U8*)data), size(size), swap(bigEndian) {}

    U8 Byte(U32 at) const { return in[at]; }
    U16 Half(U32 at) const { U16 v; memcpy(&v, in + at, 2); return swap ? __builtin_bswap16(v) : v; }
    U32 Word(U32 at) const { U32 v; memcpy(&v, in + at, 4); return swap ? __builtin_bswap32(v) : v; }
    U32 TextSize(U32 at) const { return strlen((const char*)in + at) + 1; }

    U32 End() const { return out.size(); }
    // Empty room at the end.
    U32 Room(U32 bytes, U32 align)
    {
        U32 to = (out.size() + align - 1) & ~(align - 1);
        out.resize(to + bytes);
        return to;
    }
    template <class T> T& At(U32 to) { return *(T*)&out[to]; }

    // `count` elements of 1, 2 or 4 bytes, in the byte order of this computer.
    void Copy(U32 from, U32 to, U32 elementSize, U32 count)
    {
        if (!count) return;
        for (U32 i = 0; i < count; i++) Element(from + i * elementSize, to + i * elementSize, elementSize, elementSize);
        ChunkRun run = { from, to, 0, elementSize, count };
        runs.push_back(run);
    }
    U32 Array(U32 from, U32 elementSize, U32 count, U32 align)
    {
        U32 to = Room(elementSize * count, align);
        Copy(from, to, elementSize, count);
        return to;
    }
    U32 Bytes(U32 from, U32 bytes, U32 align) { return Array(from, 1, bytes, align); }

    // Words of the file that are links: the converter writes them itself. Only for the record of what became of each byte.
    void Links(U32 from, U32 count)
    {
        ChunkRun run = { from, 0, 0, 0, count };
        runs.push_back(run);
    }
    // A structure, member by member.
    template <class T> void Record(U32 from, U32 to)
    {
        for (const FileMember* m = FileLayout<T>::kMembers; m->name; m++)
            for (int i = 0; i < m->count; i++) Element(from + m->from + i * m->fromSize, to + m->to + i * m->toSize, m->fromSize, m->toSize);
        ChunkRun run = { from, to, FileLayout<T>::kMembers, FileLayout<T>::kSize, 1 };
        runs.push_back(run);
    }
    template <class T> U32 Records(U32 from, U32 count, U32 align = alignof(T))
    {
        U32 to = Room(count * sizeof(T), align);
        for (U32 i = 0; i < count; i++) Record<T>(from + i * FileLayout<T>::kSize, to + i * sizeof(T));
        return to;
    }

    const U8* in;
    U32 size;
    bool swap;
    std::vector<U8> out;
    std::vector<ChunkRun> runs;

private:
    void Element(U32 from, U32 to, U32 fromSize, U32 toSize)
    {
        switch (fromSize) {
        case 1: out[to] = in[from]; break;
        case 2: At<U16>(to) = Half(from); break;
        default:
            if (toSize == 8) At<long long>(to) = (int)Word(from);      // -1 stays -1
            else At<U32>(to) = Word(from);
        }
    }
};

// ---- Tables of items ----

struct Item {
    U32 from, end;                  // its place in the chunk and that of the next item
};
std::vector<Item> ReadTable(const Writer& w)
{
    std::vector<Item> items(w.Half(0));
    int flags = w.Half(2);
    for (U32 i = 0; i < items.size(); i++) {
        if (flags & kTablePointers) items[i].from = w.Word(4 + 4 * i);
        else items[i].from = (flags & kTableAligned ? 16 : 8) + i * w.Word(4);
    }
    for (U32 i = 0; i < items.size(); i++) {
        items[i].end = w.size;
        for (U32 j = 0; j < items.size(); j++)
            if (items[j].from > items[i].from && items[j].from < items[i].end) items[i].end = items[j].from;
    }
    return items;
}
// The head of a table with pointers. The offsets are filled in when the items are placed.
U32 TableHead(Writer& w, U32 at = 0)
{
    U32 count = w.Half(at);
    U32 to = w.Room(offsetof(DatabaseTable, items) + count * sizeof(void*), 32);
    w.At<DatabaseTable>(to).count = count;
    w.At<DatabaseTable>(to).flags = w.Half(at + 2);
    w.Links(at, 1 + count);
    return to;
}
// A table of any kind. convert(item) places an item and returns its offset.
template <class F> void PointerTable(Writer& w, F convert)
{
    TableHead(w);
    std::vector<Item> items = ReadTable(w);
    for (U32 i = 0; i < items.size(); i++) {
        U32 to = convert(items[i]);
        w.At<PointerBits>(offsetof(DatabaseTable, offsets) + i * sizeof(void*)) = to;
    }
}
// A table whose items follow each other; a file may have a larger distance between them than the structure is long.
template <class T> void RecordTable(Writer& w)
{
    std::vector<Item> items = ReadTable(w);
    if (w.Half(2) & kTablePointers) {
        PointerTable(w, [&](Item item) { return w.Records<T>(item.from, 1); });
        return;
    }
    w.Room(sizeof(DatabaseTable), 32);
    w.At<DatabaseTable>(0).count = items.size();
    w.At<DatabaseTable>(0).flags = w.Half(2);
    w.At<DatabaseTable>(0).stride = sizeof(T);
    w.Links(0, w.Half(2) & kTableAligned ? 4 : 2);
    U32 to = w.Room(items.size() * sizeof(T), 1);
    for (U32 i = 0; i < items.size(); i++) w.Record<T>(items[i].from, to + i * sizeof(T));
}
// A table of records with an array of `count` more at the end, which starts in the last member of T.
template <class T, class Tail> U32 WithTail(Writer& w, U32 from, U32 count, U32 tailAt)
{
    U32 to = w.Room(std::max(tailAt + count * sizeof(Tail), sizeof(T)), alignof(T));
    w.Record<T>(from, to);
    for (U32 i = 0; i < count; i++) w.Record<Tail>(from + FileLayout<T>::kSize + i * FileLayout<Tail>::kSize, to + tailAt + i * sizeof(Tail));
    return to;
}

void Names(Writer& w)
{
    PointerTable(w, [&](Item item) { return w.Bytes(item.from, w.TextSize(item.from), 1); });
}
// Items that no code reads.
void Unknown(Writer& w)
{
    PointerTable(w, [&](Item item) { return w.Bytes(item.from, item.end - item.from, 8); });
}

// ---- Models ----

U32 Cloth(Writer& w, U32 from)
{
    U32 to = w.Records<ClothDef>(from, 1, 32);
    ClothDef d = w.At<ClothDef>(to);
    U32 verts = from + (U32)(PointerBits)d.verts;
    U32 corners = 0;
    for (int i = 0; i < d.vertCount; i++) corners = std::max<U32>(corners, w.Half(verts + i * FileLayout<ClothVertexDef>::kSize + 0x10));
#define PLACE(member, place) { U32 at = place; w.At<ClothDef>(to).member = (__typeof__(d.member))(PointerBits)(at - to); }
#define SOURCE(member) (from + (U32)(PointerBits)d.member)
    PLACE(verts, w.Records<ClothVertexDef>(verts, d.vertCount));
    PLACE(edges, w.Records<ClothEdge>(SOURCE(edges), d.edgeCount));
    PLACE(tris, w.Records<ClothTriangle>(SOURCE(tris), d.triCount));
    PLACE(links, w.Records<ClothEdge>(SOURCE(links), d.linkCount));
    PLACE(points, w.Array(SOURCE(points), 2, d.pointCount, 2));
    PLACE(corners, w.Array(SOURCE(corners), 2, corners, 2));
    U32 meshes = w.Records<ClothMesh>(SOURCE(meshes), d.meshCount);
    PLACE(meshes, meshes);
#undef PLACE
#undef SOURCE
    for (int i = 0; i < d.meshCount; i++) {
        U32 at = meshes + i * sizeof(ClothMesh);
        ClothMesh m = w.At<ClothMesh>(at);
        U32 ends = from + (U32)(PointerBits)m.stripEnds;
        U32 indices = m.stripCount ? w.Half(ends + 2 * (m.stripCount - 1)) : 0;
        U32 place = w.Array(from + (U32)(PointerBits)m.vertices, 2, m.vertexCount, 2) - to;
        w.At<ClothMesh>(at).vertices = (U16*)(PointerBits)place;
        place = w.Array(from + (U32)(PointerBits)m.texCoords, 4, m.vertexCount * 2, 4) - to;
        w.At<ClothMesh>(at).texCoords = (Vec2f*)(PointerBits)place;
        place = w.Array(ends, 2, m.stripCount, 2) - to;
        w.At<ClothMesh>(at).stripEnds = (U16*)(PointerBits)place;
        place = w.Array(from + (U32)(PointerBits)m.indices, 2, indices, 2) - to;
        w.At<ClothMesh>(at).indices = (U16*)(PointerBits)place;
    }
    return to;
}

// The vertex data are for the graphics chip only: positions, texture coordinates and colours of 16 bits are in the byte order of this
// computer afterwards. The display lists are streams of commands and stay as they are.
U32 ConvertModel(Writer& w, Item item)
{
    U32 from = item.from;
    if (w.Byte(from) == kObjectSecondaryModel) return Cloth(w, from);
    U32 to = w.Records<Model>(from, 1, 32);
    Model m = w.At<Model>(to);
    U32 positions = (U32)(PointerBits)m.positions, normals = (U32)(PointerBits)m.normals, texCoords = (U32)(PointerBits)m.texCoords;
    U32 batches = (U32)(PointerBits)m.batches, sets = (U32)(PointerBits)m.colorSets;
    // Normals and colours have no count: they reach to the next array.
    std::vector<U32> starts;
    U32 all[] = { positions, normals, texCoords, batches, sets, item.end - from };
    for (U32 i = 0; i < 6; i++) starts.push_back(all[i]);
    for (U32 i = 0; i < m.colorSetCount; i++) starts.push_back(w.Word(from + sets + 4 * i));
    auto lengthAt = [&](U32 at) {
        U32 end = item.end - from;
        for (U32 i = 0; i < starts.size(); i++) if (starts[i] > at && starts[i] < end) end = starts[i];
        return end - at;
    };
    if (m.batchCount) {
        U32 at = from + batches, previous = 0;
        for (;;) {
            U32 bytes = w.Word(at + 0x10);
            // The display list has to start at a multiple of 32.
            enum { kList = offsetof(ModelBatch, displayList) };
            U32 list = w.Room(((kList + 31) & ~31) + bytes, 32) + ((kList + 31) & ~31);
            U32 batch = list - kList;
            w.Record<ModelBatch>(at, batch);
            w.Copy(at + 0x20, list, 1, bytes);
            if (previous) w.At<ModelBatch>(previous).next = (ModelBatch*)(PointerBits)(batch - previous);
            else w.At<Model>(to).batches = (ModelBatch*)(PointerBits)(batch - to);
            previous = batch;
            U32 next = w.Word(at);
            if (!next) break;
            at += next;
        }
    }
    U32 place = w.Array(from + positions, 4, m.positionCount * 3, 32) - to;
    w.At<Model>(to).positions = (void*)(PointerBits)place;
    if (normals) {
        place = w.Bytes(from + normals, lengthAt(normals), 32) - to;
        w.At<Model>(to).normals = (void*)(PointerBits)place;
    }
    if (m.colorSetCount) {
        U32 table = w.Room(m.colorSetCount * sizeof(void*), 8);
        w.At<Model>(to).colorSets = (GP(void)*)(PointerBits)(table - to);
        w.Links(from + sets, m.colorSetCount);
        std::map<U32, U32> done;
        for (U32 i = 0; i < m.colorSetCount; i++) {
            U32 colors = w.Word(from + sets + 4 * i);
            if (!done.count(colors)) {
                U32 length = lengthAt(colors);
                done[colors] = (m.flags & kModelColors32 ? w.Bytes(from + colors, length, 32) : w.Array(from + colors, 2, length / 2, 32)) - to;
            }
            w.At<PointerBits>(table + i * sizeof(void*)) = done[colors];
        }
    }
    // The bones follow the texture coordinates (Model__GetBoneDefs).
    place = w.Array(from + texCoords, 4, m.texCoordCount * 2, 32) - to;
    w.At<Model>(to).texCoords = (void*)(PointerBits)place;
    if ((m.flags & kModelSkinned) && !(m.flags & kModelSharedSkeleton)) {
        U32 bones = from + texCoords + m.texCoordCount * 8;
        bones = ((bones + 3) & ~3);
        int count = w.Byte(bones + 0xC9);       // the first bone has the number of bones as its id
        w.Records<BoneDef>(bones, count ? count : 1);
    }
    return to;
}
void Models(Writer& w) { PointerTable(w, [&](Item item) { return ConvertModel(w, item); }); }

void Mirror(Writer& w)
{
    w.Records<BoneMirrorTable>(0, 1);
    U32 from = FileLayout<BoneMirrorTable>::kSize;
    w.Bytes(from, w.size - from, 1);
}

// ---- What is placed in the level ----

void Instances(Writer& w)
{
    std::vector<Item> items = ReadTable(w);
    RecordTable<Instance>(w);
    for (U32 i = 0; i < items.size(); i++) {
        U32 to = sizeof(DatabaseTable) + i * sizeof(Instance);
        U32 info = w.Records<InstanceInfo>(items[i].from + w.Word(items[i].from + 0x94), 1);
        w.At<Instance>(to).info = (InstanceInfo*)(PointerBits)(info - to);
    }
}

U32 SceneBranch(Writer& w, U32 from, std::map<U32, U32>& places)
{
    bool group = (w.Word(from + 0x14) & kSceneNode_KindMask) == kSceneNode_Group;
    U32 to = group ? w.Records<SceneGroupNode>(from, 1) : w.Records<SceneNode>(from, 1);
    places[from] = to;
    for (int child = (int)w.Word(from + 4); child != -1; child = (int)w.Word(child + 8)) SceneBranch(w, child, places);
    return to;
}
void Scene(Writer& w)
{
    std::map<U32, U32> places;
    SceneBranch(w, 0, places);
    for (std::map<U32, U32>::iterator it = places.begin(); it != places.end(); ++it) {
        SceneNode& node = w.At<SceneNode>(it->second);
        SceneNode** links[] = { &node.child, &node.next, &node.parent };
        for (int i = 0; i < 3; i++)
            if ((PointerBits)*links[i] != -1) *links[i] = (SceneNode*)(PointerBits)places.at((U32)(PointerBits)*links[i]);
    }
}

void Volumes(Writer& w)
{
    PointerTable(w, [&](Item item) {
        return WithTail<PartitionVolume, PartitionVolume::Neighbour>(w, item.from, w.Word(item.from + 0x90), offsetof(PartitionVolume, neighbours));
    });
}

void Points(Writer& w)
{
    PointerTable(w, [&](Item item) {
        U32 length = w.TextSize(item.from + FileLayout<NamedPoint>::kSize);
        U32 to = w.Room(offsetof(NamedPoint, name) + length, 4);
        w.Record<NamedPoint>(item.from, to);
        w.Copy(item.from + FileLayout<NamedPoint>::kSize, to + offsetof(NamedPoint, name), 1, length);
        return to;
    });
}

void Paths(Writer& w)
{
    PointerTable(w, [&](Item item) { return WithTail<PathData, Vec3f>(w, item.from, w.Word(item.from + 0x40), offsetof(PathData, points)); });
}

void LevelEmitters(Writer& w)
{
    PointerTable(w, [&](Item item) {        // two texts, one behind the other
        U32 texts = item.from + FileLayout<LevelEmitter>::kSize;
        U32 length = w.TextSize(texts);
        length += w.TextSize(texts + length);
        U32 to = w.Room(offsetof(LevelEmitter, effect) + length, 4);
        w.Record<LevelEmitter>(item.from, to);
        w.Copy(texts, to + offsetof(LevelEmitter, effect), 1, length);
        return to;
    });
}

// ---- Pictures and effects ----

void Materials(Writer& w)
{
    PointerTable(w, [&](Item item) { return WithTail<Material, MaterialStage>(w, item.from, w.Byte(item.from + 4), offsetof(Material, stages)); });
}

// The pictures and palettes stay in the format of the graphics chip: all of them are copied in one piece, at the end of the block.
struct Pictures {
    Pictures(Writer& w, U32 from) : w(w), from(from) {}
    void Convert(U32 to)
    {
        links.push_back(to);
        U32 mips = (U32)(PointerBits)w.At<TextureDesc>(to).mips;
        if (!mips) return;
        U32 place = w.Records<TextureDesc>(mips, 1);
        w.At<TextureDesc>(to).mips = (TextureDesc*)(PointerBits)place;
        Convert(place);
    }
    void Finish()
    {
        U32 first = w.size;
        for (U32 i = 0; i < links.size(); i++) {
            TextureDesc& d = w.At<TextureDesc>(links[i]);
            if (d.data) first = std::min(first, (U32)(PointerBits)d.data);
            if (d.tlut) first = std::min(first, (U32)(PointerBits)d.tlut);
        }
        first &= ~31;
        U32 to = w.Bytes(first, w.size - first, 32);
        for (U32 i = 0; i < links.size(); i++) {
            TextureDesc& d = w.At<TextureDesc>(links[i]);
            if (d.data) d.data = (char*)((PointerBits)d.data - first + to);
            if (d.tlut) d.tlut = (char*)((PointerBits)d.tlut - first + to);
        }
    }
    Writer& w;
    U32 from;
    std::vector<U32> links;
};
void Textures(Writer& w)
{
    U32 count = w.Word(0);
    WithTail<TextureSetFile, TextureDesc>(w, 0, count, offsetof(TextureSetFile, textures));
    Pictures pictures(w, 0);
    for (U32 i = 0; i < count; i++) pictures.Convert(offsetof(TextureSetFile, textures) + i * sizeof(TextureDesc));
    TextureSetFile head = w.At<TextureSetFile>(0);
    if (head.partCount) {
        U32 parts = w.Records<ImagePart>(head.partOffset, head.partCount);
        w.At<TextureSetFile>(0).partOffset = parts;
    }
    pictures.Finish();
}
void AnimatedTexture(Writer& w)
{
    U32 count = w.Word(0xC);
    WithTail<TextureAnimFile, TextureDesc>(w, 0, count, offsetof(TextureAnimFile, frames));
    Pictures pictures(w, 0);
    for (U32 i = 0; i < count; i++) pictures.Convert(offsetof(TextureAnimFile, frames) + i * sizeof(TextureDesc));
    pictures.Finish();
}

void Particles(Writer& w)
{
    PointerTable(w, [&](Item item) {
        return WithTail<ParticleDef, ParticleFollowUp>(w, item.from, w.Half(item.from + 0x152), offsetof(ParticleDef, followUps));
    });
}
void Effects(Writer& w)
{
    PointerTable(w, [&](Item item) {
        return WithTail<ParticleEffectDef, ParticleEffectDef::Item>(w, item.from, w.Word(item.from), offsetof(ParticleEffectDef, items));
    });
}

// ---- Animations and scripts ----

// The distance that the loader adds to the place of the member itself, less 1.
template <class T> void SetDistance(Writer& w, U32 member, U32 to)
{
    w.At<PointerBits>(member) = (PointerBits)to - (PointerBits)member - 1;
}
U32 Target(const Writer& w, U32 at) { U32 distance = w.Word(at); return distance ? at + distance + 1 : 0; }

void Animations(Writer& w)
{
    w.Records<AnimationTable>(0, 1);
    U32 list = Target(w, 4), joints = Target(w, 8);
    U32 count = w.Half(0);
    U32 toJoints = joints ? w.Records<AnimJoint>(joints, w.Half(2)) : 0;
    if (joints) SetDistance<AnimJoint>(w, offsetof(AnimationTable, joints), toJoints);
    U32 toList = w.Room(count * sizeof(void*), 8);
    w.Links(list, count);
    if (list) SetDistance<void>(w, offsetof(AnimationTable, animations), toList);
    std::map<U32, U32> keys;
    for (U32 i = 0; i < count; i++) {
        U32 from = Target(w, list + 4 * i);
        U32 anim = w.Records<Animation>(from, 1);
        SetDistance<Animation>(w, toList + i * sizeof(void*), anim);
        U32 trackCount = w.Half(from + 0x12), tracks = Target(w, from + 0x14);
        if (!tracks) continue;
        U32 toTracks = w.Records<AnimationTrack>(tracks, trackCount);
        SetDistance<AnimationTrack>(w, anim + offsetof(Animation, tracks), toTracks);
        for (U32 j = 0; j < trackCount; j++) {
            U32 track = tracks + j * FileLayout<AnimationTrack>::kSize, toTrack = toTracks + j * sizeof(AnimationTrack);
            U32 joint = Target(w, track + 4), curves = Target(w, track + 8);
            if (joint) SetDistance<AnimJoint>(w, toTrack + offsetof(AnimationTrack, joint), toJoints + (joint - joints) / FileLayout<AnimJoint>::kSize * sizeof(AnimJoint));
            if (!curves) continue;
            U32 curveCount = __builtin_popcount(w.Half(track));
            U32 toCurves = w.Records<AnimCurve>(curves, curveCount);
            SetDistance<AnimCurve>(w, toTrack + offsetof(AnimationTrack, curves), toCurves);
            for (U32 k = 0; k < curveCount; k++) {
                U32 curve = curves + k * FileLayout<AnimCurve>::kSize;
                U32 first = Target(w, curve + 4), keyCount = w.Half(curve);
                if (!first) continue;
                U32 toKeys = keys.count(first) ? keys[first] : (keys[first] = w.Records<AnimKey>(first, keyCount));
                SetDistance<AnimKey>(w, toCurves + k * sizeof(AnimCurve) + offsetof(AnimCurve, keys), toKeys);
            }
        }
    }
}

// The tables of a bank, then its samples, each an image of a .dsp file: a head, and data for the sound chip.
void Bank(Writer& w)
{
    U32 bank = w.Records<SoundBankData>(0, 1);
    SoundBankData d = w.At<SoundBankData>(bank);
    U32 samples = Target(w, 0x14), sounds = Target(w, 0x18), variations = Target(w, 0x1C);
    U32 toSamples = w.Records<SoundBankSample>(samples, d.sampleCount);
    U32 toSounds = w.Records<SoundDef>(sounds, d.soundCount);
    U32 toVariations = w.Records<SoundVariation>(variations, d.variationCount);
    if (samples) SetDistance<void>(w, offsetof(SoundBankData, samples), toSamples);
    if (sounds) SetDistance<void>(w, offsetof(SoundBankData, sounds), toSounds);
    if (variations) SetDistance<void>(w, offsetof(SoundBankData, variations), toVariations);
    for (int i = 0; i < d.soundCount; i++) {
        U32 from = sounds + i * FileLayout<SoundDef>::kSize, to = toSounds + i * sizeof(SoundDef);
        U32 name = Target(w, from), sample = Target(w, from + 4);
        if (name) SetDistance<char>(w, to + offsetof(SoundDef, name), w.Bytes(name, w.TextSize(name), 1));
        if (sample) SetDistance<void>(w, to + offsetof(SoundDef, sample), toSamples + (sample - samples) / FileLayout<SoundBankSample>::kSize * sizeof(SoundBankSample));
    }
    for (int i = 0; i < d.variationCount; i++) {
        U32 from = variations + i * FileLayout<SoundVariation>::kSize, to = toVariations + i * sizeof(SoundVariation);
        U32 name = Target(w, from), entries = Target(w, from + 0x10), count = w.Word(from + 8);
        if (name) SetDistance<char>(w, to + offsetof(SoundVariation, name), w.Bytes(name, w.TextSize(name), 1));
        if (!entries) continue;
        U32 toEntries = w.Room(count * sizeof(void*), 8);
        w.Links(entries, count);
        SetDistance<void>(w, to + offsetof(SoundVariation, entries), toEntries);
        for (U32 j = 0; j < count; j++) {
            U32 sound = Target(w, entries + 4 * j);
            if (sound) SetDistance<void>(w, toEntries + j * sizeof(void*), toSounds + (sound - sounds) / FileLayout<SoundDef>::kSize * sizeof(SoundDef));
        }
    }
    U32 base = w.Room(w.size - d.sampleBase, 32);
    w.At<SoundBankData>(bank).sampleBase = base;
    for (int i = 0; i < d.sampleCount; i++) {
        enum { kHead = FileLayout<DspAdpcmHeader>::kSize };
        U32 offset = w.Word(samples + i * FileLayout<SoundBankSample>::kSize), bytes = w.Word(samples + i * FileLayout<SoundBankSample>::kSize + 4);
        w.Record<DspAdpcmHeader>(d.sampleBase + offset, base + offset);
        w.Copy(d.sampleBase + offset + kHead, base + offset + kHead, 1, bytes - kHead);
    }
}

void Script(Writer& w)
{
    w.Records<ts_Script>(0, 1);
    ts_Script s = w.At<ts_Script>(0);
    if (s.magic != 0xFEEDBEEF) return;
#define PLACE(member, place) if (s.member) { U32 at = place; w.At<ts_Script>(0).member = (__typeof__(s.member))(PointerBits)at; }
#define SOURCE(member) (U32)(PointerBits)s.member
    PLACE(code, w.Array(SOURCE(code), 4, s.codeSize / 4, 4));
    PLACE(imports, w.Records<ts_Import>(SOURCE(imports), s.importCount));
    PLACE(vars, w.Records<ts_VarDef>(SOURCE(vars), s.varCount));
    if (s.stringCount) {
        PLACE(strings, w.Array(SOURCE(strings), 4, s.stringCount, 4));
        U32 texts = SOURCE(stringText), end = texts;
        for (U32 i = 0; i < s.stringCount; i++) {
            U32 text = texts + w.Word(SOURCE(strings) + 4 * i);
            end = std::max(end, text + w.TextSize(text));
        }
        PLACE(stringText, w.Bytes(texts, end - texts, 1));
    }
    // No script of the disc has labels. `labelText` is 0x12345678 then and only says that there are debug words: it stays.
#undef PLACE
#undef SOURCE
}

void Curves(Writer& w)
{
    PointerTable(w, [&](Item item) {
        U32 floats = (w.Word(item.from + 0x10) * 3 + 1) * 2;
        U32 to = w.Room(offsetof(KeyCurve, keys) + floats * 4, 4);
        w.Record<KeyCurve>(item.from, to);
        w.Copy(item.from + FileLayout<KeyCurve>::kSize, to + offsetof(KeyCurve, keys), 4, floats);
        return to;
    });
}

// ---- Collision ----

U32 OctreeBranchAt(Writer& w, U32 from, U32 part, U32 toPart, U32 triangles, U32 toTriangles)
{
    U32 children = w.Half(from), count = w.Half(from + 2), childCount = __builtin_popcount(children);
    U32 to = w.Room(offsetof(OctreeNode, data) + (count + childCount) * sizeof(void*), 8);
    w.At<OctreeNode>(to).children = children;
    w.At<OctreeNode>(to).count = count;
    w.Links(from, 1 + count + childCount);
    for (U32 i = 0; i < count; i++) {
        U32 triangle = part + w.Word(from + 4 + 4 * i);
        w.At<PointerBits>(to + offsetof(OctreeNode, data) + i * sizeof(void*)) = triangle - triangles + toTriangles - toPart;
    }
    for (U32 i = 0; i < childCount; i++) {
        U32 child = OctreeBranchAt(w, part + w.Word(from + 4 + 4 * (count + i)), part, toPart, triangles, toTriangles);
        w.At<PointerBits>(to + offsetof(OctreeNode, data) + (count + i) * sizeof(void*)) = child - toPart;
    }
    return to;
}
void Terrain(Writer& w)
{
    enum { kLayers = 32 };
    w.Array(0, 4, kLayers, 32);
    U32 from = kLayers * 4;
    for (int layer = 0; layer < kLayers; layer++) {
        U32 bytes = w.Word(4 * layer);
        if (!bytes) continue;
        U32 to = w.Records<TerrainPartHeader>(from, 1, 32);
        TerrainPartHeader h = w.At<TerrainPartHeader>(to);
        U32 corners = from + FileLayout<TerrainPartHeader>::kSize;
        w.Array(corners, 4, h.cornerCount * 3, 4);
        U32 colors = corners + h.cornerCount * 12;
        w.Array(colors, 4, h.colorCount * 3, 4);
        U32 triangles = colors + h.colorCount * 12;
        U32 toTriangles = w.Records<TerrainTriangle>(triangles, h.triangleCount, 4);
        OctreeBranchAt(w, triangles + h.triangleCount * FileLayout<TerrainTriangle>::kSize, from, to, triangles, toTriangles);
        w.Room(0, 32);
        w.At<U32>(4 * layer) = w.End() - to;
        from += bytes;
    }
}

U32 BoxNode(Writer& w, U32 from)
{
    U32 to = w.Records<StaticBoxNode>(from, 1);
    StaticBoxNode node = w.At<StaticBoxNode>(to);
    if (node.boxes) {
        U32 boxes = w.Records<StaticBox>(from + (U32)(PointerBits)node.boxes, node.count);
        w.At<StaticBoxNode>(to).boxes = (StaticBox*)(PointerBits)(boxes - to);
    }
    for (int i = 0; i < 4; i++) {
        if (!node.children[i]) continue;
        U32 child = BoxNode(w, from + (U32)(PointerBits)node.children[i]);
        w.At<StaticBoxNode>(to).children[i] = (StaticBoxNode*)(PointerBits)(child - to);
    }
    return to;
}
void StaticBoxes(Writer& w)
{
    enum { kHead = 0xA0, kLayers = 32 };
    w.Array(0, 4, kHead / 4, 32);
    U32 from = kHead;
    for (int layer = 0; layer < kLayers; layer++) {
        U32 bytes = w.Word(4 + 4 * layer);
        if (!bytes) continue;
        U32 to = BoxNode(w, from);
        w.Room(0, 8);
        w.At<U32>(4 + 4 * layer) = w.End() - to;
        from += bytes;
    }
}

// ---- Values without structures ----

void Words(Writer& w)
{
    U32 words = w.size / 4;
    w.Array(0, 4, words, 32);
    w.Bytes(words * 4, w.size - words * 4, 1);
}
void Raw(Writer& w) { w.Bytes(0, w.size, 32); }

// Records of the packed .var files (engine/packed_variables.cpp): a head, then a text, a number or some floats.
void PackedVariables(Writer& w)
{
    w.Room(w.size, 32);
    U32 at = 0;
    while (at + 8 <= w.size && w.Byte(at) != 0xEE) {
        U32 head = w.Word(at);
        U32 heads = head == 0 ? 2 : 1;
        w.Copy(at, at, 4, heads);
        at += heads * 4;
        int type = head >> 16;
        if (head < 2 || type == 10) {           // names of files and contexts, strings
            U32 bytes = (w.TextSize(at) + 3) & ~3;
            w.Copy(at, at, 1, bytes);
            at += bytes;
        } else {
            U32 words = type == 11 ? 3 : type == 12 ? 16 : type == 13 ? 9 : 1;
            w.Copy(at, at, 4, words);
            at += words * 4;
        }
    }
    if (at < w.size) w.Copy(at, at, 1, w.size - at);
}

struct Kind {
    void (*convert)(Writer& w);
    bool bigEndian;
};
Kind KindOf(int type)
{
    enum { kLittle = false, kBig = true };
    Kind raw = { Raw, kBig };
    switch (type) {
#define KIND(type, convert, order) case type: { Kind k = { convert, order }; return k; }
    KIND(kChunkModels22, Models, kBig)
    KIND(kChunkModels23, Models, kBig)
    KIND(kChunkAiScript, Script, kLittle)
    KIND(kChunkAnimScript, Script, kLittle)
    KIND(kChunkInstances, Instances, kBig)
    KIND(kChunkEmitterDefs, RecordTable<EmitterDef>, kBig)
    KIND(kChunkParticles, Particles, kBig)
    KIND(kChunkEffects, Effects, kBig)
    KIND(kChunkMaterials, Materials, kBig)
    KIND(kChunkSceneTree, Scene, kBig)
    KIND(kChunkPartitionVolumes, Volumes, kBig)
    KIND(kChunkSwooshes, RecordTable<SwooshDef>, kBig)
    KIND(kChunkSwooshGenerators, RecordTable<SwooshGeneratorDef>, kBig)
    KIND(kChunkTextures, Textures, kBig)
    KIND(kChunkTextures86, Textures, kBig)
    KIND(kChunkSurfaceTypes, Names, kBig)
    KIND(kChunkEmitterNames, Names, kBig)
    KIND(kChunkEffectNames, Names, kBig)
    KIND(kChunkParticleNames, Names, kBig)
    KIND(kChunkSwooshNames, Names, kBig)
    KIND(kChunkSwooshGeneratorNames, Names, kBig)
    KIND(kChunkAnimatedTexture, AnimatedTexture, kBig)
    KIND(kChunkLevelEmitters, LevelEmitters, kBig)
    KIND(kChunkKeyCurves, Curves, kLittle)
    KIND(kChunkAnimations, Animations, kLittle)
    KIND(kChunkMirrorTable, Mirror, kBig)
    KIND(kChunkMirrorGroups, Words, kBig)
    KIND(kChunkLights, RecordTable<Light>, kBig)
    KIND(kChunkNamedPoints, Points, kBig)
    KIND(kChunkPaths, Paths, kBig)
    KIND(0x210, Unknown, kBig)
    KIND(0x280, Terrain, kLittle)
    KIND(0x281, StaticBoxes, kLittle)
    KIND(0x283, Words, kLittle)
    KIND(kChunkPackedVariables, PackedVariables, kBig)
    KIND(kChunkSoundBank, Bank, kBig)
    KIND(kChunkEnvSounds, RecordTable<EnvSoundDef>, kBig)
    KIND(kChunkEnvZones, RecordTable<EnvZoneDef>, kBig)
    KIND(kChunkLightGlows, RecordTable<LightGlowRecord>, kBig)
    KIND(kChunkWaterSurfaces, RecordTable<WaterPoolRecord>, kBig)
#undef KIND
    // Texts, and the level settings and cutscene scripts, whose readers convert each value (game/files/property_stream.cpp).
    default: return raw;
    }
}

struct Block {
    Block* next;
    char* data;
};
}

char* Chunk__ToHost(DatabaseFile* owner, DatabaseChunk* chunk, const char* data)
{
    Kind kind = KindOf(chunk->type);
    Writer w(data, chunk->size, kind.bigEndian);
    kind.convert(w);
    if (gChunkConverted) gChunkConverted(chunk, data, w.runs.data(), w.runs.size());
    Block* block = (Block*)MemAlloc(sizeof(Block), 8);
    block->data = (char*)MemAlloc(w.out.size(), 32);
    memcpy(block->data, w.out.data(), w.out.size());
    block->next = (Block*)owner->blocks;
    owner->blocks = block;
    chunk->size = w.out.size();
    return block->data;
}

void Chunk__Discard(DatabaseFile* owner)
{
    Block* block = (Block*)owner->blocks;
    owner->blocks = block->next;
    MemFree(block->data);
    MemFree(block);
}

void Chunk__FreeBlocks(DatabaseFile* owner)
{
    while (owner->blocks) Chunk__Discard(owner);
}
