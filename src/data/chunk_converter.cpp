// One converter for each kind of chunk: from the bytes on the disc to the structures of the host (port/chunk_converter.h).
// Each one checks what the loader of the game trusts: links, counts, and numbers of things in the same chunk (chunk_writer.h).
#include "data/chunk_converter.h"
#include "data/chunk_writer.h"
#include "data/chunk_layouts.h"
#include "math/color.h"
#include "game/cutscene_tables.h"
#include "game/functions.h"
#include <algorithm>
#include <map>
#include <unistd.h>
#include <vector>

#undef LAYOUT
#undef MEMBER
#undef POINTER
#define LAYOUT(T, size, members) const FileMember FileLayout<T>::kMembers[] = { members { 0, 0, 0, 0, 0, 0 } };
#define MEMBER(at, member, size, count) { #member, at, offsetof(Record, member), size, sizeof(((Record*)0)->member), count },
#define POINTER(at, member, count) { #member, at, offsetof(Record, member), 4, sizeof(void*), count },
#include "file_layouts.inc"

void (*gChunkConverted)(DatabaseChunk* chunk, const char* data, const ChunkRun* runs, int count);
void (*gChunkFault)(const char* message);

namespace {
typedef Writer::U64 U64;

// ---- Tables of items ----

struct Item {
    U32 from, end;                  // its place in the chunk and that of the next item
};
std::vector<Item> ReadTable(Writer& w)
{
    U32 count = w.Half(0), flags = w.Half(2);
    std::vector<Item> items;
    U32 kind = flags & (kTablePointers | kTableRecords);
    if (kind != kTablePointers && kind != kTableRecords) { w.Fault(2, "a table with the flags %#x", flags); return items; }
    if (flags & kTableRelocated) { w.Fault(2, "a table whose offsets are pointers already"); return items; }
    if (!count) return items;
    U32 stride = w.Word(4), head = kind == kTablePointers ? 4 + 4 * count : flags & kTableAligned ? 16 : 8;
    if (!w.Has(0, kind == kTablePointers ? head : head + (U64)count * stride)) return items;
    items.resize(count);
    std::vector<U32> starts;
    for (U32 i = 0; i < count; i++) {
        U32 from = kind == kTablePointers ? w.Word(4 + 4 * i) : head + i * stride;
        if (from < head || from > w.size) { w.Fault(kind == kTablePointers ? 4 + 4 * i : 4, "item %u of %u would be at %#x", i, count, from); items.clear(); return items; }
        items[i].from = from;
        starts.push_back(from);
    }
    std::sort(starts.begin(), starts.end());
    for (U32 i = 0; i < count; i++) {
        std::vector<U32>::iterator next = std::upper_bound(starts.begin(), starts.end(), items[i].from);
        items[i].end = next == starts.end() ? w.size : *next;
    }
    return items;
}
// A table of pointers. convert(item) places an item and returns its offset.
template <class F> void PointerTable(Writer& w, F convert)
{
    std::vector<Item> items = ReadTable(w);
    if (!items.empty() && !(w.Half(2) & kTablePointers)) { w.Fault(2, "a table of pointers was expected"); return; }
    U32 links = offsetof(DatabaseTable, items);
    w.Room(std::max<U32>(links + items.size() * sizeof(void*), sizeof(DatabaseTable)), 32);
    w.Copy(0, 0, 2, 2);
    w.Links(4, links, items.size());
    for (U32 i = 0; i < items.size() && w.Good(); i++) {
        w.item = i;
        U32 to = convert(items[i]);
        w.At<PointerBits>(links + i * sizeof(void*)) = to;
    }
    w.item = -1;
}
// A table whose items follow each other; a file may have a larger distance between them than the structure is long.
template <class T> void RecordTable(Writer& w)
{
    std::vector<Item> items = ReadTable(w);
    if (w.Half(2) & kTablePointers) {
        PointerTable(w, [&](Item item) { return w.Records<T>(item.from, 1); });
        return;
    }
    if (items.size() && w.Word(4) < FileLayout<T>::kSize) { w.Fault(4, "%u bytes from item to item, but an item has %u", w.Word(4), (U32)FileLayout<T>::kSize); return; }
    w.Room(sizeof(DatabaseTable), 32);
    w.Copy(0, 0, 2, 2);
    w.Links(4, offsetof(DatabaseTable, stride), 1);
    w.At<DatabaseTable>(0).stride = sizeof(T);
    U32 to = w.Room(items.size() * sizeof(T), 1);
    for (U32 i = 0; i < items.size(); i++) w.Record<T>(items[i].from, to + i * sizeof(T));
}
// A record with an array of `count` more at the end, which starts in the last member of T.
template <class T, class Tail> U32 WithTail(Writer& w, U32 from, U32 count, U32 tailAt)
{
    U32 tail = from + FileLayout<T>::kSize;
    if (!w.Has(from, FileLayout<T>::kSize) || !w.Has(tail, (U64)count * FileLayout<Tail>::kSize)) return 0;
    U32 to = w.Room(std::max<U64>(tailAt + (U64)count * sizeof(Tail), sizeof(T)), alignof(T));
    w.Record<T>(from, to);
    for (U32 i = 0; i < count && w.Good(); i++) w.Record<Tail>(tail + i * FileLayout<Tail>::kSize, to + tailAt + i * sizeof(Tail));
    return to;
}

void Names(Writer& w)
{
    PointerTable(w, [&](Item item) { return w.Text(item.from); });
}
// Items that no code reads.
void Unknown(Writer& w)
{
    PointerTable(w, [&](Item item) { return w.Bytes(item.from, item.end - item.from, 8); });
}

// ---- Models ----

// `count` numbers of 16 bits, of which the bits of `mask` have to be below `limit`.
void Below(Writer& w, U32 from, U32 count, U32 limit, U32 mask, const char* what)
{
    if (!w.Has(from, count * 2ull)) return;
    for (U32 i = 0; i < count; i++) {
        U32 n = w.Half(from + 2 * i) & mask;
        if (n >= limit) { w.Fault(from + 2 * i, "%s %u of %u", what, n, limit); return; }
    }
}

// The number of a material: with a bit in the high byte it is one of the level.
void UseMaterial(Writer& w, U32 at)
{
    U32 number = w.Word(at);
    w.Use(number & 0xFF000000 ? kLevelMaterials : kChunkMaterials, number & 0xFFFFFF, at);
}

U32 Cloth(Writer& w, U32 from)
{
    if (w.Half(from + 2) & kModelSkinned) w.Fault(from + 2, "a cloth with the flag of a skinned model");
    U32 to = w.Records<ClothDef>(from, 1, 32);
    ClothDef d = w.At<ClothDef>(to);
#define SOURCE(member) (from + (U32)(PointerBits)d.member)
#define PLACE(member, place) { U32 at = place; w.At<ClothDef>(to).member = (__typeof__(d.member))(PointerBits)(at - to); }
    U32 corners = 0;
    if (w.Has(SOURCE(verts), (U64)d.vertCount * FileLayout<ClothVertexDef>::kSize))
        for (int i = 0; i < d.vertCount; i++) corners = std::max<U32>(corners, w.Half(SOURCE(verts) + i * FileLayout<ClothVertexDef>::kSize + 0x10));
    if (d.lodVertex >= d.vertCount || d.windVertex >= d.vertCount) w.Fault(from + 0x34, "vertices %u and %u of %u", d.lodVertex, d.windVertex, d.vertCount);
    Below(w, SOURCE(edges), d.edgeCount * 2, d.vertCount, 0xFFFF, "vertex");
    Below(w, SOURCE(tris), d.triCount * 3, d.vertCount, 0xFFFF, "vertex");
    Below(w, SOURCE(links), d.linkCount * 2, d.vertCount, 0xFFFF, "vertex");
    Below(w, SOURCE(points), d.pointCount, d.vertCount, 0xFFFF, "vertex");
    Below(w, SOURCE(corners), corners, d.vertCount, kClothIndexMask, "vertex");
    PLACE(verts, w.Records<ClothVertexDef>(SOURCE(verts), d.vertCount));
    PLACE(edges, w.Records<ClothEdge>(SOURCE(edges), d.edgeCount));
    PLACE(tris, w.Records<ClothTriangle>(SOURCE(tris), d.triCount));
    PLACE(links, w.Records<ClothEdge>(SOURCE(links), d.linkCount));
    PLACE(points, w.Array(SOURCE(points), 2, d.pointCount, 2));
    PLACE(corners, w.Array(SOURCE(corners), 2, corners, 2));
    U32 meshes = w.Records<ClothMesh>(SOURCE(meshes), d.meshCount);
    PLACE(meshes, meshes);
#undef PLACE
#undef SOURCE
    for (int i = 0; i < d.meshCount && w.Good(); i++) {
        U32 at = meshes + i * sizeof(ClothMesh);
        ClothMesh m = w.At<ClothMesh>(at);
        UseMaterial(w, from + (U32)(PointerBits)d.meshes + i * FileLayout<ClothMesh>::kSize);
        U32 vertices = from + (U32)(PointerBits)m.vertices, ends = from + (U32)(PointerBits)m.stripEnds, indices = from + (U32)(PointerBits)m.indices;
        U32 count = 0;
        for (int k = 0; k < m.stripCount && w.Good(); k++) {
            U32 end = w.Half(ends + 2 * k);
            if (end < count) w.Fault(ends + 2 * k, "a strip ends at %u, before the one in front of it", end);
            count = end;
        }
        Below(w, vertices, m.vertexCount, d.vertCount, kClothIndexMask, "vertex");
        Below(w, indices, count, m.vertexCount, 0xFFFF, "render vertex");
        U32 place = w.Array(vertices, 2, m.vertexCount, 2) - to;
        w.At<ClothMesh>(at).vertices = (U16*)(PointerBits)place;
        place = w.Array(from + (U32)(PointerBits)m.texCoords, 4, m.vertexCount * 2, 4) - to;
        w.At<ClothMesh>(at).texCoords = (Vec2f*)(PointerBits)place;
        place = w.Array(ends, 2, m.stripCount, 2) - to;
        w.At<ClothMesh>(at).stripEnds = (U16*)(PointerBits)place;
        place = w.Array(indices, 2, count, 2) - to;
        w.At<ClothMesh>(at).indices = (U16*)(PointerBits)place;
    }
    return to;
}

// The display list of a batch for the host. The console's tools cut a model into strips of about ten vertices, 20,000 in a picture, and each costs the host's graphics
// library as much as a long one. So here strips that follow each other become one, with vertices twice in between, whose triangles have no area. All others are the
// same, in the same order. The largest model has 62,000 vertices then; Aurora counts those that it draws at once with 16 bits.
class HostList {
public:
    // Commands other than primitives.
    void Commands(const U8* from, U32 size)
    {
        bytes.insert(bytes.end(), from, from + size);
        strip = {};
    }
    // vertices: behind the command and their number
    void Primitive(U32 command, const U8* vertices, U32 count, U32 size, U32 low)
    {
        bool isStrip = (command & 0xF8) == kStrip;
        if (isStrip && count < 3) return;       // nothing is drawn
        U32 stride = count ? size / count : 0;
        if (!isStrip || strip.command != command || strip.stride != stride || strip.count + 3 + count > 0xFFFF) {
            ++runs;
            format = low;
            strip.command = isStrip ? command : 0;
            strip.stride = stride;
            strip.count = count;
            strip.at = bytes.size();
            bytes.insert(bytes.end(), vertices - 3, vertices + size);
            return;
        }
        const std::vector<U8> last(bytes.end() - stride, bytes.end());
        bytes.insert(bytes.end(), last.begin(), last.end());
        // The next one has to begin at an even place, or its triangles would show their backs.
        U32 again = strip.count % 2 ? 2 : 1;
        for (U32 i = 0; i < again; i++) bytes.insert(bytes.end(), vertices, vertices + stride);
        bytes.insert(bytes.end(), vertices, vertices + size);
        strip.count += 1 + again + count;
        bytes[strip.at + 1] = strip.count >> 8;
        bytes[strip.at + 2] = strip.count;
    }
    // Puts the list into the block, for the batch at `batch`.
    void Place(Writer& w, U32 batch)
    {
        U32 to = w.Room(bytes.size(), 32);
        if (!w.Good()) return;
        std::copy(bytes.begin(), bytes.end(), w.out.begin() + to);
        w.At<ModelBatch>(batch).hostList = to - batch;
        w.At<ModelBatch>(batch).hostListSize = bytes.size();
        // Every rigid batch on the disc joins to one strip. Keep its layout for
        // the scenery pass, so it need not decode the commands a second time.
        if (runs == 1 && strip.command && !(format & 0x1ff) && ((format >> 9) & 3) >= 2) {
            ModelBatch& b = w.At<ModelBatch>(batch);
            b.hostVertices = b.hostList + strip.at + 3;
            b.hostCount = strip.count;
            b.hostStride = strip.stride;
            b.hostFormat = format >> 9;
        }
    }

private:
    enum { kStrip = 0x98 };
    std::vector<U8> bytes;
    U32 runs = 0, format = 0;
    struct { U32 command, stride, count, at; } strip = {};      // the last one, if another can follow. at: of its command
};

// Goes through the display lists of a model: the commands have to be whole, and it finds how many elements of each array they use.
class DisplayLists {
public:
    enum { kPositions, kNormals, kColors, kTexCoords, kArrays };
    U32 used[kArrays] = {};

    DisplayLists(Writer& w, bool colors32) : w(w), colorSize(colors32 ? 4 : 2) {}
    void Scan(U32 at, U32 bytes, HostList& host)
    {
        if (!w.Has(at, bytes)) return;
        U32 commands = 0;           // where those begin that are not in `host` yet, 0 for none
        for (U32 end = at + bytes; at < end && w.Good();) {
            U32 start = at, command = w.Byte(at++), length;
            if (command == kNop) continue;
            if (command >= kPrimitive) length = 2;
            else if (command == kLoadCp) length = 5;
            else if (command == kLoadXf) length = end - at >= 4 ? 4 + 4 * (w.Half(at) + 1) : 4;
            else if (command == kLoadBp || (command & ~0x18u) == kLoadIndexed) length = 4;
            else { w.Fault(start, "a display list has the unknown command %#x", command); return; }
            if (length > end - at) { w.Fault(start, "a display list ends inside a command"); return; }
            if (command == kLoadCp) {
                if (w.Byte(at) == kVertexLow) low = w.Word(at + 1);
                if (w.Byte(at) == kVertexHigh) high = w.Word(at + 1);
            }
            at += length;
            if (command < kPrimitive) {
                if (!commands) commands = start;
                continue;
            }
            if (commands) host.Commands(w.in + commands, start - commands);
            commands = 0;
            U32 vertices = at, count = w.Half(at - 2);
            at = Vertices(at, count, end);
            if (w.Good()) host.Primitive(command, w.in + vertices, count, at - vertices, low);
        }
        if (commands && w.Good()) host.Commands(w.in + commands, at - commands);
    }

private:
    // Commands of the graphics chip, and the registers that say what a vertex consists of
    enum { kNop = 0, kLoadCp = 8, kLoadXf = 0x10, kLoadIndexed = 0x20, kLoadBp = 0x61, kPrimitive = 0x80, kVertexLow = 0x50, kVertexHigh = 0x60 };
    enum { kNone, kDirect, kIndex8, kIndex16 };

    U32 Vertices(U32 at, U32 count, U32 end)
    {
        struct { int array, offset, bytes; } parts[12];
        int n = 0;
        U32 stride = __builtin_popcount(low & 0x1FF);           // the numbers of the matrices
        for (int i = 0; i < 12; i++) {
            int type = i < 4 ? low >> (9 + 2 * i) & 3 : high >> 2 * (i - 4) & 3;
            int array = i < 2 ? i : i < 4 ? kColors : kTexCoords;
            if (type == kNone) continue;
            if (type == kDirect) {
                if (array != kColors) { w.Fault(at, "a display list has %s without an array", array == kPositions ? "positions" : array == kNormals ? "normals" : "texture coordinates"); return end; }
                stride += colorSize;
                continue;
            }
            parts[n].array = array;
            parts[n].offset = stride;
            parts[n++].bytes = type == kIndex8 ? 1 : 2;
            stride += type == kIndex8 ? 1 : 2;
        }
        if ((U64)count * stride > end - at) { w.Fault(at, "a display list ends inside its %u vertices", count); return end; }
        const U8* p = w.in + at;
        for (int k = 0; k < n; k++) {
            U32 highest = 0;
            const U8* q = p + parts[k].offset;
            if (parts[k].bytes == 1) for (U32 i = 0; i < count; i++, q += stride) highest = std::max<U32>(highest, q[0]);
            else for (U32 i = 0; i < count; i++, q += stride) highest = std::max<U32>(highest, q[0] << 8 | q[1]);
            if (count) used[parts[k].array] = std::max(used[parts[k].array], highest + 1);
        }
        return at + count * stride;
    }

    Writer& w;
    U32 colorSize, low = 0, high = 0;
};

// About every eighth model has 256 as the number of its colours, whether it has fewer or more. Here that becomes the number that its display lists use.
enum { kManyColors = 256 };

void Bones(Writer& w, U32 from)
{
    enum { kSize = FileLayout<BoneDef>::kSize };
    int count = std::max<int>(w.Byte(from + 0xC9), 1);          // the first bone has the number of bones as its id
    U32 to = w.Records<BoneDef>(from, count);
    if (!w.Good()) return;
    // The loader follows the numbers of the first child and of the next bone; 0 is none.
    std::vector<bool> seen(count);
    std::vector<int> open(1, 0);
    seen[0] = true;
    while (!open.empty()) {
        int bone = open.back();
        open.pop_back();
        const BoneDef& d = w.At<BoneDef>(to + bone * sizeof(BoneDef));
        long long links[2] = { (long long)(PointerBits)d.child, (long long)(PointerBits)d.next };
        for (int i = 0; i < 2; i++) {
            if (!links[i]) continue;
            if (links[i] < 0 || links[i] >= count) { w.Fault(from + bone * kSize + 0x80 + 4 * i, "bone %d leads to bone %lld of %d", bone, links[i], count); return; }
            if (seen[links[i]]) { w.Fault(from + bone * kSize + 0x80 + 4 * i, "two bones lead to bone %lld", links[i]); return; }
            seen[links[i]] = true;
            open.push_back(links[i]);
        }
        for (int i = 0; i < 2; i++)
            if (d.followBone[i] >= count) { w.Fault(from + bone * kSize + 0xCE + i, "bone %d follows bone %d of %d", bone, d.followBone[i], count); return; }
    }
}

// The vertex data are for the graphics chip only: positions, texture coordinates and colours of 16 bits are in the byte order of this
// computer afterwards. The display lists are streams of commands and stay as they are; the host draws another one (HostList).
U32 ConvertModel(Writer& w, Item item)
{
    U32 from = item.from, type = w.Byte(from);
    if (type == kObjectSecondaryModel) return Cloth(w, from);
    if (type != kObjectRenderModel) { w.Fault(from, "a model of the type %#x", type); return 0; }
    U32 to = w.Records<Model>(from, 1, 32);
    Model m = w.At<Model>(to);
    U32 positions = (U32)(PointerBits)m.positions, normals = (U32)(PointerBits)m.normals, texCoords = (U32)(PointerBits)m.texCoords;
    U32 batches = (U32)(PointerBits)m.batches, sets = (U32)(PointerBits)m.colorSets, normalCount = m.normalCount;
    DisplayLists lists(w, m.flags & kModelColors32);
    if (m.batchCount) {
        U32 at = from + batches, previous = 0;
        while (w.Good()) {
            U32 bytes = w.Word(at + 0x10);
            if (!w.Has(at, 0x20ull + bytes)) break;
            // The display list has to start at a multiple of 32.
            enum { kList = offsetof(ModelBatch, displayList) };
            U32 list = w.Room(((kList + 31) & ~31) + (U64)bytes, 32) + ((kList + 31) & ~31);
            U32 batch = list - kList;
            w.Record<ModelBatch>(at, batch);
            w.Copy(at + 0x20, list, 1, bytes);
            HostList host;
            lists.Scan(at + 0x20, bytes, host);
            if (w.Good()) host.Place(w, batch);
            UseMaterial(w, at + 4);
            if (w.Word(at + 8) != 0xFFFFFFFF) UseMaterial(w, at + 8);
            if (previous) w.At<ModelBatch>(previous).next = (ModelBatch*)(PointerBits)(batch - previous);
            else w.At<Model>(to).batches = (ModelBatch*)(PointerBits)(batch - to);
            previous = batch;
            U32 next = w.Word(at);
            if (!next) break;
            if (!w.Has(at, next) || next < 0x20) { w.Fault(at, "the next batch would be %#x bytes behind this one", next); break; }
            at += next;
        }
    }
    U32 place = w.Array(from + positions, 4, m.positionCount * (U64)3, 32) - to;
    w.At<Model>(to).positions = (void*)(PointerBits)place;
    // Where the arrays are that a model without normals or colours points to instead.
    std::map<U32, U32> places;
    places[positions] = place;
    if (normalCount) {
        places[normals] = place = w.Array(from + normals, 1, normalCount * (U64)3, 32) - to;
        w.At<Model>(to).normals = (void*)(PointerBits)place;
    }
    U32 colorCount = m.colorCount;
    if (colorCount == kManyColors) colorCount = lists.used[DisplayLists::kColors];
    if (colorCount && !m.colorSetCount) w.Fault(from + 0x94, "a model with %u colours, but no set of them", colorCount);
    if (m.colorSetCount && w.Has(from + sets, m.colorSetCount * (U64)4)) {
        U32 table = w.Room(m.colorSetCount * (U64)sizeof(void*), 8), size = m.flags & kModelColors32 ? 4 : 2;
        w.At<Model>(to).colorSets = (GP(void)*)(PointerBits)(table - to);
        w.Links(from + sets, table, m.colorSetCount);
        for (U32 i = 0; i < m.colorSetCount && w.Good(); i++) {
            U32 colors = w.Word(from + sets + 4 * i);
            // A colour of 4 bytes is red, green, blue and alpha in this order, not a number.
            if (!places.count(colors)) places[colors] = (size == 4 ? w.Array(from + colors, 1, colorCount * (U64)4, 32) : w.Array(from + colors, 2, colorCount, 32)) - to;
            w.At<PointerBits>(table + i * sizeof(void*)) = places[colors];
        }
    }
    w.At<Model>(to).colorCount = colorCount;
    // The bones follow the texture coordinates (Model__GetBoneDefs).
    places[texCoords] = place = w.Array(from + texCoords, 4, m.texCoordCount * (U64)2, 32) - to;
    w.At<Model>(to).texCoords = (void*)(PointerBits)place;
    if (!normalCount) w.At<Model>(to).normals = (void*)(PointerBits)places[normals];
    if (!m.colorSetCount) w.At<Model>(to).colorSets = (GP(void)*)(PointerBits)places[sets];

    U32 counts[DisplayLists::kArrays] = { (U32)m.positionCount, normalCount, colorCount, (U32)m.texCoordCount };
    const char* names[DisplayLists::kArrays] = { "positions", "normals", "colours", "texture coordinates" };
    for (int i = 0; i < DisplayLists::kArrays; i++)
        if (lists.used[i] > counts[i]) w.Fault(from, "its display lists use %u %s, it has %u", lists.used[i], names[i], counts[i]);
    if ((m.flags & kModelSkinned) && !(m.flags & kModelSharedSkeleton)) Bones(w, (from + texCoords + m.texCoordCount * 8 + 3) & ~3);
    return to;
}
void Models(Writer& w)
{
    bool skeleton = false;
    PointerTable(w, [&](Item item) {
        U32 to = ConvertModel(w, item), flags = w.Half(item.from + 2);
        if (w.Byte(item.from) == kObjectRenderModel && (flags & kModelSkinned)) {
            if (!(flags & kModelSharedSkeleton)) skeleton = true;
            else if (!skeleton) w.Fault(item.from + 2, "it uses the skeleton of a model before it, but none has one");
        }
        return to;
    });
}

void Mirror(Writer& w)
{
    w.Records<BoneMirrorTable>(0, 1);
    U32 from = FileLayout<BoneMirrorTable>::kSize, names = w.Half(0), pairs = w.Half(2);
    if (!w.Has(from, names * (U64)kMirrorNameSize + pairs * (U64)sizeof(BoneMirrorPair))) return;
    for (U32 i = 0; i < names; i++)
        if (!memchr(w.in + from + i * kMirrorNameSize, 0, kMirrorNameSize)) w.Fault(from + i * kMirrorNameSize, "a name has more than %d letters", kMirrorNameSize - 1);
    w.Bytes(from, w.size - from, 1);
}
void MirrorGroups(Writer& w)
{
    enum { kGroups = 32 };
    w.Array(0, 4, w.size / 4, 32);
    for (int i = 0; i < kGroups; i++)
        if (w.Word(4 * i) >= kGroups) w.Fault(4 * i, "group %u of %d", w.Word(4 * i), kGroups);
}

// ---- What is placed in the level ----

void Instances(Writer& w)
{
    std::vector<Item> items = ReadTable(w);
    if (!items.empty() && !(w.Half(2) & kTableRecords)) { w.Fault(2, "a table of records was expected"); return; }
    RecordTable<Instance>(w);
    for (U32 i = 0; i < items.size() && w.Good(); i++) {
        w.item = i;
        U32 to = sizeof(DatabaseTable) + i * sizeof(Instance), at = w.Word(items[i].from + 0x94);
        if (w.Half(items[i].from + 2) & kInstanceLods) w.Fault(items[i].from + 2, "an instance with levels of detail, which the game has none of");
        if (w.Word(items[i].from + 8) != 0xFFFFFFFF) w.Fault(items[i].from + 8, "colours for a second level of detail");
        w.Use(kChunkModels22, w.Word(items[i].from + 0x78), items[i].from + 0x78);
        U32 info = w.Records<InstanceInfo>(items[i].from + at, 1);
        w.At<Instance>(to).info = (InstanceInfo*)(PointerBits)(info - to);
        long long linked = (PointerBits)w.At<InstanceInfo>(info).linked;
        if (linked != -1 && (linked < 0 || linked >= (long long)items.size())) w.Fault(items[i].from + at + 0x14, "it is linked to item %lld of %d", linked, (int)items.size());
    }
    w.item = -1;
}

void Scene(Writer& w)
{
    // Nodes whose children are still to be placed. The game goes down the tree by recursion, so its depth is limited.
    struct Open { U32 from, depth; };
    enum { kMaxDepth = 256 };
    std::map<U32, U32> places;
    auto place = [&](U32 from) {
        if (places.count(from)) { w.Fault(from, "two links lead to the same node"); return; }
        bool group = (w.Word(from + 0x14) & kSceneNode_KindMask) == kSceneNode_Group;
        places[from] = group ? w.Records<SceneGroupNode>(from, 1) : w.Records<SceneNode>(from, 1);
        if ((w.Word(from + 0x14) & kSceneNode_KindMask) == kSceneNode_Instance) w.Use(kChunkInstances, w.Word(from), from);
    };
    place(0);
    std::vector<Open> open(1, Open{ 0, 0 });
    while (!open.empty() && w.Good()) {
        Open node = open.back();
        open.pop_back();
        if (node.depth == kMaxDepth) w.Fault(node.from, "the tree has more than %d levels", kMaxDepth);
        for (U32 child = w.Word(node.from + 4); child != 0xFFFFFFFF && w.Good(); child = w.Word(child + 8)) {
            place(child);
            open.push_back(Open{ child, node.depth + 1 });
        }
    }
    for (std::map<U32, U32>::iterator it = places.begin(); it != places.end() && w.Good(); ++it) {
        SceneNode& node = w.At<SceneNode>(it->second);
        SceneNode** links[] = { &node.child, &node.next, &node.parent };
        for (int i = 0; i < 3; i++) {
            if ((PointerBits)*links[i] == -1) continue;
            std::map<U32, U32>::iterator to = places.find((U32)(PointerBits)*links[i]);
            if (to == places.end()) { w.Fault(it->first + 4 + 4 * i, "a link leads to %#x, where no node is", (U32)(PointerBits)*links[i]); break; }
            *links[i] = (SceneNode*)(PointerBits)to->second;
        }
    }
}

void Volumes(Writer& w)
{
    U32 volumes = w.Half(0);
    PointerTable(w, [&](Item item) {
        U32 count = w.Word(item.from + 0x90), to = WithTail<PartitionVolume, PartitionVolume::Neighbour>(w, item.from, count, offsetof(PartitionVolume, neighbours));
        w.Use(kChunkSceneTree, w.Word(item.from + 0x88), item.from + 0x88);
        for (U32 i = 0; i < count && w.Good(); i++) {
            U32 at = item.from + FileLayout<PartitionVolume>::kSize + i * FileLayout<PartitionVolume::Neighbour>::kSize;
            if (w.Word(at) >= volumes) w.Fault(at, "its neighbour is volume %u of %u", w.Word(at), volumes);
        }
        return to;
    });
}

void Points(Writer& w)
{
    PointerTable(w, [&](Item item) {
        U32 name = item.from + FileLayout<NamedPoint>::kSize, length = w.TextSize(name);
        U32 to = w.Room(offsetof(NamedPoint, name) + length, 4);
        w.Record<NamedPoint>(item.from, to);
        w.Copy(name, to + offsetof(NamedPoint, name), 1, length);
        return to;
    });
}

void Paths(Writer& w)
{
    enum { kFewestPoints = 2 };
    PointerTable(w, [&](Item item) {
        U32 count = w.Word(item.from + 0x40);
        if (count < kFewestPoints) w.Fault(item.from + 0x40, "a path with %u points", count);
        return WithTail<PathData, Vec3f>(w, item.from, count, offsetof(PathData, points));
    });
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
    PointerTable(w, [&](Item item) {
        U32 count = w.Byte(item.from + 4);
        for (U32 i = 0; i < count; i++) {
            U32 stage = item.from + FileLayout<Material>::kSize + i * FileLayout<MaterialStage>::kSize;
            if (!(w.Byte(stage + 7) & kMaterialStage_DefaultTexture)) w.Use(kChunkTextures, w.Half(stage), stage);
        }
        return WithTail<Material, MaterialStage>(w, item.from, count, offsetof(Material, stages));
    });
}

// The pictures and palettes stay in the format of the graphics chip: all of them are copied in one piece, at the end of the block.
struct Pictures {
    // `read`: the end of the records in front of the pictures
    Pictures(Writer& w, U32 read) : w(w), first(w.size), read(read) {}
    void Read(U32 end) { read = std::max(read, end); }
    // A texture whose record is at `from`, and its smaller versions.
    void Convert(U32 from, U32 to)
    {
        enum { kMaxSide = 1024, kMaxLevels = 11 };          // of the chip
        for (int level = 0; w.Good(); level++) {
            const TextureDesc d = w.At<TextureDesc>(to);
            U32 data = (U32)(PointerBits)d.data, tlut = (U32)(PointerBits)d.tlut, mips = (U32)(PointerBits)d.mips;
            links.push_back(to);
            U64 picture = PictureBytes(d), palette = PaletteBytes(d);
            if (!picture || d.width > kMaxSide || d.height > kMaxSide) { w.Fault(from, "a picture of %u by %u dots in the format %#x", d.width, d.height, d.format); return; }
            if (data && palette && !tlut) { w.Fault(from + 0x1C, "a picture without its palette"); return; }
            if ((data && !w.Has(data, picture)) || (tlut && !w.Has(tlut, palette))) return;     // a few are only filled by the game
            if (data) first = std::min(first, data);
            if (tlut) first = std::min(first, tlut);
            if (!mips) return;
            if (level == kMaxLevels) { w.Fault(from + 4, "a texture has more than %d levels", kMaxLevels); return; }
            Read(mips + FileLayout<TextureDesc>::kSize);
            U32 place = w.Records<TextureDesc>(mips, 1);
            w.At<TextureDesc>(to).mips = (TextureDesc*)(PointerBits)place;
            from = mips;
            to = place;
        }
    }
    void Finish()
    {
        first &= ~31;
        if (first + 31 < read) w.Fault(first, "a picture or palette lies among the records, which end at %#x", read);
        // What the tools left behind the records. Nobody reads it.
        if (read < first) w.Bytes(read, first - read, 1);
        U32 to = w.Bytes(first, w.size - first, 32);
        for (U32 i = 0; i < links.size() && w.Good(); i++) {
            TextureDesc& d = w.At<TextureDesc>(links[i]);
            if (d.data) d.data = (char*)((PointerBits)d.data - first + to);
            if (d.tlut) d.tlut = (char*)((PointerBits)d.tlut - first + to);
        }
    }
    // The chip has its pictures in tiles of 32 bytes: 8 by 8, 8 by 4 or 4 by 4 dots. The formats are those that TexBind__Create
    // (graphics/texture_binds.cpp) knows. 0 for any other.
    static U64 PictureBytes(const TextureDesc& d)
    {
        U32 kind = d.format & kFormat_KindMask, size = d.format & kFormat_SizeMask;
        bool palette = kind == kFormat_Palette || kind == kFormat_PaletteAlpha;
        auto tiles = [&](U32 wide, U32 high) { return (U64)((d.width + wide - 1) / wide) * ((d.height + high - 1) / high) * 32; };
        if ((size == 0 && palette) || (size == 5 && kind == kFormat_Color)) return tiles(8, 8);
        if (size == 1 && (palette || kind == kFormat_IntensityAlpha)) return tiles(8, 4);
        if (size == 2) return tiles(4, 4);
        if (size == 4 && kind == kFormat_ColorAlpha)
            return d.format & kFormat_SecondImage ? tiles(8, 8) + tiles(8, 4) : tiles(4, 4) * 2;    // the alpha as a second picture, or 32 bits a dot
        return 0;
    }
    static U64 PaletteBytes(const TextureDesc& d)
    {
        U32 kind = d.format & kFormat_KindMask, colors = (d.format & kFormat_SizeMask) == 0 ? 16 : 256;
        if (kind != kFormat_Palette && kind != kFormat_PaletteAlpha) return 0;
        return colors * 2 * (d.format & kFormat_SecondImage ? 2 : 1);
    }
    Writer& w;
    U32 first, read;
    std::vector<U32> links;
};
void Textures(Writer& w)
{
    enum { kHead = FileLayout<TextureSetFile>::kSize, kDesc = FileLayout<TextureDesc>::kSize, kPart = FileLayout<ImagePart>::kSize };
    U32 count = w.Word(0);
    WithTail<TextureSetFile, TextureDesc>(w, 0, count, offsetof(TextureSetFile, textures));
    if (!w.Good()) return;
    TextureSetFile head = w.At<TextureSetFile>(0);
    if (head.flags < 0) w.Fault(4, "a texture set whose offsets are pointers already");
    Pictures pictures(w, kHead + count * kDesc);
    for (U32 i = 0; i < count && w.Good(); i++) {
        w.item = i;
        pictures.Convert(kHead + i * kDesc, offsetof(TextureSetFile, textures) + i * sizeof(TextureDesc));
        if (w.Word(kHead + i * kDesc + 0x18) >= (U32)head.groups) w.Fault(kHead + i * kDesc + 0x18, "group %u of %u", w.Word(kHead + i * kDesc + 0x18), head.groups);
    }
    w.item = -1;
    if (head.partCount) {
        U32 parts = w.Records<ImagePart>(head.partOffset, head.partCount), end = head.partOffset + head.partCount * kPart;
        w.At<TextureSetFile>(0).partOffset = parts;
        for (int i = 0; i < head.partCount && w.Good(); i++)
            if (w.Half(head.partOffset + i * kPart + 8) >= count) w.Fault(head.partOffset + i * kPart + 8, "part %d is of texture %u of %u", i, w.Half(head.partOffset + i * kPart + 8), count);
        pictures.Read(end);
    }
    pictures.Finish();
}
void AnimatedTexture(Writer& w)
{
    U32 count = w.Word(0xC);
    if (!count || w.Word(8) >= count) w.Fault(8, "picture %u of %u", w.Word(8), count);
    WithTail<TextureAnimFile, TextureDesc>(w, 0, count, offsetof(TextureAnimFile, frames));
    Pictures pictures(w, FileLayout<TextureAnimFile>::kSize + count * FileLayout<TextureDesc>::kSize);
    for (U32 i = 0; i < count && w.Good(); i++) {
        w.item = i;
        pictures.Convert(FileLayout<TextureAnimFile>::kSize + i * FileLayout<TextureDesc>::kSize, offsetof(TextureAnimFile, frames) + i * sizeof(TextureDesc));
    }
    w.item = -1;
    pictures.Finish();
}

// The first and the last picture of a particle or swoosh. The highest four numbers have a meaning of their own (ParticleDef__Fixup).
void UsePictures(Writer& w, U32 at)
{
    enum { kFirstSpecial = 0xFFFC };
    if (w.Half(at) >= kFirstSpecial) return;
    w.Use(kChunkTextures, w.Half(at), at);
    w.Use(kChunkTextures, w.Half(at + 2), at + 2);
}
void Particles(Writer& w)
{
    PointerTable(w, [&](Item item) {
        UsePictures(w, item.from + 0xC);
        return WithTail<ParticleDef, ParticleFollowUp>(w, item.from, w.Half(item.from + 0x152), offsetof(ParticleDef, followUps));
    });
}
void Swooshes(Writer& w)
{
    PointerTable(w, [&](Item item) {
        UsePictures(w, item.from + 6);
        return w.Records<SwooshDef>(item.from, 1);
    });
}
void Effects(Writer& w)
{
    PointerTable(w, [&](Item item) {
        U32 count = w.Word(item.from), to = WithTail<ParticleEffectDef, ParticleEffectDef::Item>(w, item.from, count, offsetof(ParticleEffectDef, items));
        for (U32 i = 0; i < count && w.Good(); i++) {
            U32 at = item.from + FileLayout<ParticleEffectDef>::kSize + i * FileLayout<ParticleEffectDef::Item>::kSize;
            if (!(w.Byte(at + 0xD) & ParticleEffectDef::kItemUnused)) w.Use(kChunkParticles, w.Word(at), at);
        }
        return to;
    });
}

// ---- Animations and scripts ----

// The distance that the loader adds to the place of the member itself, less 1.
template <class T> void SetDistance(Writer& w, U32 member, U32 to)
{
    w.At<PointerBits>(member) = (PointerBits)to - (PointerBits)member - 1;
}
// Where such a distance in the file leads; 0 for none.
U32 Target(Writer& w, U32 at) { U32 distance = w.Word(at); return distance ? at + distance + 1 : 0; }
// The number of the record that a link at `at` leads to, in an array of `count` records of `size` bytes.
U32 RecordAt(Writer& w, U32 at, U32 target, U32 array, U32 size, U32 count)
{
    U32 distance = target - array;
    if (target >= array && distance % size == 0 && distance / size < count) return distance / size;
    w.Fault(at, "a link leads to %#x, which is none of the %u records at %#x", target, count, array);
    return 0;
}

void Animations(Writer& w)
{
    enum { kTrackBits = kTrackPosition | kTrackScale | kTrackRotation };
    w.Records<AnimationTable>(0, 1);
    U32 list = Target(w, 4), joints = Target(w, 8);
    U32 count = w.Half(0), jointCount = w.Half(2);
    U32 toJoints = joints ? w.Records<AnimJoint>(joints, jointCount) : 0;
    if (joints) SetDistance<AnimJoint>(w, offsetof(AnimationTable, joints), toJoints);
    if (!jointCount != !joints) w.Fault(8, "the table has %u joints and %s link to them", jointCount, joints ? "a" : "no");
    if (count && !list) w.Fault(4, "the table has %u animations, but no link to them", count);
    U32 toList = w.Room(count * sizeof(void*), 8);
    w.Links(list, toList, count);
    if (list) SetDistance<void>(w, offsetof(AnimationTable, animations), toList);
    std::map<std::pair<U32, U32>, U32> keys;
    for (U32 i = 0; i < count && w.Good(); i++) {
        w.item = i;
        U32 from = Target(w, list + 4 * i);
        if (!from) { w.Fault(list + 4 * i, "there is no link to the animation"); break; }
        U32 anim = w.Records<Animation>(from, 1);
        SetDistance<Animation>(w, toList + i * sizeof(void*), anim);
        U32 trackCount = w.Half(from + 0x12), tracks = Target(w, from + 0x14);
        if (!tracks != !trackCount) w.Fault(from + 0x14, "it has %u tracks and %s link to them", trackCount, tracks ? "a" : "no");
        if (!tracks) continue;
        U32 toTracks = w.Records<AnimationTrack>(tracks, trackCount);
        SetDistance<AnimationTrack>(w, anim + offsetof(Animation, tracks), toTracks);
        for (U32 j = 0; j < trackCount && w.Good(); j++) {
            U32 track = tracks + j * FileLayout<AnimationTrack>::kSize, toTrack = toTracks + j * sizeof(AnimationTrack);
            U32 joint = Target(w, track + 4), curves = Target(w, track + 8), mask = w.Half(track);
            if (mask & ~kTrackBits) w.Fault(track, "a track with the unknown curves %#x", mask);
            if (joint) SetDistance<AnimJoint>(w, toTrack + offsetof(AnimationTrack, joint), toJoints + RecordAt(w, track + 4, joint, joints, FileLayout<AnimJoint>::kSize, jointCount) * sizeof(AnimJoint));
            if (!curves != !mask) w.Fault(track + 8, "a track has the curves %#x and %s link to them", mask, curves ? "a" : "no");
            if (!curves) continue;
            U32 curveCount = __builtin_popcount(mask);
            U32 toCurves = w.Records<AnimCurve>(curves, curveCount);
            SetDistance<AnimCurve>(w, toTrack + offsetof(AnimationTrack, curves), toCurves);
            for (U32 k = 0; k < curveCount && w.Good(); k++) {
                U32 curve = curves + k * FileLayout<AnimCurve>::kSize;
                U32 first = Target(w, curve + 4), keyCount = w.Half(curve), current = w.Half(curve + 2);
                if (keyCount ? !first || current >= keyCount : first || current) w.Fault(curve, "a curve with %u keys is at key %u and has %s link to them", keyCount, current, first ? "a" : "no");
                if (!first) continue;
                std::pair<U32, U32> run(first, keyCount);
                U32 toKeys = keys.count(run) ? keys[run] : (keys[run] = w.Records<AnimKey>(first, keyCount));
                SetDistance<AnimKey>(w, toCurves + k * sizeof(AnimCurve) + offsetof(AnimCurve, keys), toKeys);
            }
        }
    }
    w.item = -1;
}

// The tables of a bank, then its samples, each an image of a .dsp file: a head, and data for the sound chip.
void Bank(Writer& w)
{
    enum { kMagic = 0x534D4F44, kVersion = 0x1004, kMaxShuffled = 32 };
    enum { kSample = FileLayout<SoundBankSample>::kSize, kSound = FileLayout<SoundDef>::kSize, kVariation = FileLayout<SoundVariation>::kSize, kHead = FileLayout<DspAdpcmHeader>::kSize };
    if (w.Word(0) != kMagic || w.Word(4) != kVersion) w.Fault(0, "a sound bank of the kind %#x %#x, not SMOD 0x1004", w.Word(0), w.Word(4));
    U32 bank = w.Records<SoundBankData>(0, 1);
    SoundBankData d = w.At<SoundBankData>(bank);
    U32 samples = Target(w, 0x14), sounds = Target(w, 0x18), variations = Target(w, 0x1C);
    // Three bytes that the tools left behind the head. Nobody reads them.
    U32 tables = std::min(samples ? samples : w.size, std::min(sounds ? sounds : w.size, variations ? variations : w.size));
    if (tables > FileLayout<SoundBankData>::kSize && tables < w.size) w.Bytes(FileLayout<SoundBankData>::kSize, tables - FileLayout<SoundBankData>::kSize, 1);
    U32 toSamples = w.Records<SoundBankSample>(samples, d.sampleCount);
    U32 toSounds = w.Records<SoundDef>(sounds, d.soundCount);
    U32 toVariations = w.Records<SoundVariation>(variations, d.variationCount);
    if (samples) SetDistance<void>(w, offsetof(SoundBankData, samples), toSamples);
    if (sounds) SetDistance<void>(w, offsetof(SoundBankData, sounds), toSounds);
    if (variations) SetDistance<void>(w, offsetof(SoundBankData, variations), toVariations);
    for (int i = 0; i < d.soundCount && w.Good(); i++) {
        U32 from = sounds + i * kSound, to = toSounds + i * sizeof(SoundDef);
        U32 name = Target(w, from), sample = Target(w, from + 4);
        if (!name || !sample) { w.Fault(from, "sound %d has no name or no sample", i); break; }
        SetDistance<char>(w, to + offsetof(SoundDef, name), w.Text(name));
        SetDistance<void>(w, to + offsetof(SoundDef, sample), toSamples + RecordAt(w, from + 4, sample, samples, kSample, d.sampleCount) * sizeof(SoundBankSample));
    }
    for (int i = 0; i < d.variationCount && w.Good(); i++) {
        U32 from = variations + i * kVariation, to = toVariations + i * sizeof(SoundVariation);
        U32 name = Target(w, from), entries = Target(w, from + 0x10), mode = w.Word(from + 4), count = w.Word(from + 8);
        if (!name || !entries || !count || mode < kVariationRandom || mode > kVariationSequential || (mode == kVariationShuffle && count > kMaxShuffled)) {
            w.Fault(from, "variation %d has the mode %u and %u sounds", i, mode, count);
            break;
        }
        SetDistance<char>(w, to + offsetof(SoundVariation, name), w.Text(name));
        U32 toEntries = w.Room(count * (U64)sizeof(void*), 8);
        w.Links(entries, toEntries, count);
        SetDistance<void>(w, to + offsetof(SoundVariation, entries), toEntries);
        for (U32 j = 0; j < count && w.Good(); j++)
            SetDistance<void>(w, toEntries + j * sizeof(void*), toSounds + RecordAt(w, entries + 4 * j, Target(w, entries + 4 * j), sounds, kSound, d.soundCount) * sizeof(SoundDef));
    }
    if (!w.Has(d.sampleBase, 0)) return;
    U32 base = w.Room(w.size - d.sampleBase, 32);
    w.At<SoundBankData>(bank).sampleBase = base;
    std::map<U32, U32> taken;           // begin and end of the samples so far
    for (int i = 0; i < d.sampleCount && w.Good(); i++) {
        U32 offset = w.Word(samples + i * kSample), bytes = w.Word(samples + i * kSample + 4);
        if (bytes < kHead || !w.Has((U64)d.sampleBase + offset, bytes)) { w.Fault(samples + i * kSample, "sample %d has %u bytes at %#x", i, bytes, offset); break; }
        // Two may be the same, but where they only overlap the head of one would be sound of the other.
        std::map<U32, U32>::iterator next = taken.upper_bound(offset);
        bool overlap = next != taken.end() && next->first < offset + bytes;
        if (next != taken.begin()) { --next; overlap = overlap || (next->first != offset && next->second > offset); }
        if (overlap) { w.Fault(samples + i * kSample, "sample %d overlaps another one", i); break; }
        taken[offset] = std::max(taken[offset], offset + bytes);
        w.Record<DspAdpcmHeader>(d.sampleBase + offset, base + offset);
        w.Copy(d.sampleBase + offset + kHead, base + offset + kHead, 1, bytes - kHead);
        // Two digits of 4 bits for each byte of the sound
        U32 digits = w.Word(d.sampleBase + offset + 4);
        if (digits > (bytes - kHead) * 2ull) w.Fault(d.sampleBase + offset + 4, "sample %d has %u half bytes of sound in %u bytes", i, digits, bytes - kHead);
    }
}

void Script(Writer& w)
{
    w.Records<ts_Script>(0, 1);
    ts_Script s = w.At<ts_Script>(0);
    if (s.magic != 0xFEEDBEEF) w.Fault(0, "a script begins with %#x, not with 0xfeedbeef", s.magic);
    if (s.labels) w.Fault(0x34, "a script with labels, which no script of the game has");
    if (s.importCount < 0 || (s.importCount && !s.imports) || (s.varCount && !s.vars)) w.Fault(0x10, "a script with %d imports and %u variables, but no link to them", s.importCount, s.varCount);
#define PLACE(member, place) if (s.member) { U32 at = place; w.At<ts_Script>(0).member = (__typeof__(s.member))(PointerBits)at; }
#define SOURCE(member) (U32)(PointerBits)s.member
    PLACE(code, w.Array(SOURCE(code), 4, s.codeSize / 4, 4));
    PLACE(imports, w.Records<ts_Import>(SOURCE(imports), s.importCount));
    PLACE(vars, w.Records<ts_VarDef>(SOURCE(vars), s.varCount));
    if (s.stringCount && w.Has(SOURCE(strings), s.stringCount * 4ull)) {
        PLACE(strings, w.Array(SOURCE(strings), 4, s.stringCount, 4));
        U32 texts = SOURCE(stringText), end = texts;
        for (U32 i = 0; i < s.stringCount && w.Good(); i++) {
            U32 offset = w.Word(SOURCE(strings) + 4 * i);
            if (!w.Has((U64)texts + offset, 1)) break;
            end = std::max(end, texts + offset + w.TextSize(texts + offset));
        }
        PLACE(stringText, w.Bytes(texts, end - texts, 1));
    }
    for (U32 i = 0; i < s.varCount && w.Good(); i++) {
        U32 at = SOURCE(vars) + i * FileLayout<ts_VarDef>::kSize, first = w.Word(at + 0xC);
        if (w.Word(at + 0x10) == TS_STRING && first != 0xFFFFFFFF && first >= s.stringCount) w.Fault(at + 0xC, "variable %u is text %u of %u", i, first, s.stringCount);
    }
    // `labelText` is 0x12345678 in all scripts of the disc and only says that there are debug words: it stays.
#undef PLACE
#undef SOURCE
}

void Curves(Writer& w)
{
    PointerTable(w, [&](Item item) {
        U64 floats = (w.Word(item.from + 0x10) * 3ull + 1) * 2;
        if (!w.Has(item.from + FileLayout<KeyCurve>::kSize, floats * 4)) return 0u;
        U32 to = w.Room(offsetof(KeyCurve, keys) + floats * 4, 4);
        w.Record<KeyCurve>(item.from, to);
        w.Copy(item.from + FileLayout<KeyCurve>::kSize, to + offsetof(KeyCurve, keys), 4, floats);
        return to;
    });
}

// ---- Collision ----

// A part of the terrain mesh: its triangles and the tree of cells that names them.
struct TerrainPart {
    Writer& w;
    U32 from, to;                       // the head
    U32 triangles, toTriangles, count;

    U32 Cell(U32 at, int depth)
    {
        enum { kMaxDepth = sizeof(OctreePath().cells) / sizeof(OctreeCell), kSize = FileLayout<TerrainTriangle>::kSize };
        U32 children = w.Half(at), found = w.Half(at + 2), childCount = __builtin_popcount(children), links = offsetof(OctreeNode, data);
        if (depth == kMaxDepth || children > 0xFF) { w.Fault(at, "a cell of the terrain with the children %#x at depth %d", children, depth); return 0; }
        U32 place = w.Room(links + (found + childCount) * sizeof(void*), 8);
        w.Copy(at, place, 2, 2);
        w.Links(at + 4, place + links, found + childCount);
        for (U32 i = 0; i < found && w.Good(); i++) {
            U32 triangle = RecordAt(w, at + 4 + 4 * i, from + w.Word(at + 4 + 4 * i), triangles, kSize, count);
            w.At<PointerBits>(place + links + i * sizeof(void*)) = toTriangles + triangle * sizeof(TerrainTriangle) - to;
        }
        for (U32 i = 0; i < childCount && w.Good(); i++) {
            U32 child = Cell(from + w.Word(at + 4 + 4 * (found + i)), depth + 1);
            w.At<PointerBits>(place + links + (found + i) * sizeof(void*)) = child - to;
        }
        return place;
    }
};
U32 Index(const Index24& i) { return i.b[0] | i.b[1] << 8 | i.b[2] << 16; }        // in the byte order of the file on every computer
void Terrain(Writer& w)
{
    enum { kLayers = 32, kHead = FileLayout<TerrainPartHeader>::kSize, kTriangle = FileLayout<TerrainTriangle>::kSize };
    w.Array(0, 4, kLayers, 32);
    U32 from = kLayers * 4;
    for (int layer = 0; layer < kLayers && w.Good(); layer++) {
        U32 bytes = w.Word(4 * layer);
        if (!bytes || !w.Has(from, bytes)) continue;
        w.item = layer;
        U32 to = w.Records<TerrainPartHeader>(from, 1, 32);
        TerrainPartHeader h = w.At<TerrainPartHeader>(to);
        if (!w.Has(from + kHead, (h.cornerCount + (U64)h.colorCount) * 12 + (U64)(U32)h.triangleCount * kTriangle)) break;
        U32 corners = from + kHead, colors = corners + h.cornerCount * 12;
        w.Array(corners, 4, h.cornerCount * 3, 4);
        w.Array(colors, 4, h.colorCount * 3, 4);
        TerrainPart part = { w, from, to, colors + h.colorCount * 12, 0, (U32)h.triangleCount };
        part.toTriangles = w.Records<TerrainTriangle>(part.triangles, part.count, 4);
        for (U32 i = 0; i < part.count && w.Good(); i++) {
            const TerrainTriangle& t = w.At<TerrainTriangle>(part.toTriangles + i * sizeof(TerrainTriangle));
            U32 highest = std::max(std::max<U32>(t.corner0, t.corner1), Index(t.corner2));
            if (highest >= h.cornerCount) w.Fault(part.triangles + i * kTriangle, "triangle %u has corner %u of %u", i, highest, h.cornerCount);
            if (t.shade && h.colorCount && Index(t.color) >= h.colorCount) w.Fault(part.triangles + i * kTriangle + 0x20, "triangle %u has colour %u of %u", i, Index(t.color), h.colorCount);
        }
        // The cells follow the triangles at once, but the game looks for them at a multiple of 8.
        w.Room(0, 8);
        part.Cell(part.triangles + part.count * kTriangle, 0);
        w.Room(0, 32);
        w.At<U32>(4 * layer) = w.End() - to;
        from += bytes;
    }
    w.item = -1;
}

U32 BoxNode(Writer& w, U32 from, int depth)
{
    enum { kMaxDepth = 64 };
    if (depth == kMaxDepth) { w.Fault(from, "the tree of boxes has more than %d levels", kMaxDepth); return 0; }
    U32 to = w.Records<StaticBoxNode>(from, 1);
    StaticBoxNode node = w.At<StaticBoxNode>(to);
    if (!node.boxes && node.count) w.Fault(from + 0x24, "%u boxes, but no link to them", node.count);
    if (node.boxes) {
        U32 at = from + (U32)(PointerBits)node.boxes, boxes = w.Records<StaticBox>(at, node.count);
        w.At<StaticBoxNode>(to).boxes = (StaticBox*)(PointerBits)(boxes - to);
        for (U32 i = 0; i < node.count && w.Good(); i++)
            if (w.Word(at + i * FileLayout<StaticBox>::kSize) != kShapeObb) w.Fault(at + i * FileLayout<StaticBox>::kSize, "a box of the type %u", w.Word(at + i * FileLayout<StaticBox>::kSize));
    }
    for (int i = 0; i < 4 && w.Good(); i++) {
        if (!node.children[i]) continue;
        U32 child = BoxNode(w, from + (U32)(PointerBits)node.children[i], depth + 1);
        w.At<StaticBoxNode>(to).children[i] = (StaticBoxNode*)(PointerBits)(child - to);
    }
    return to;
}
void StaticBoxes(Writer& w)
{
    enum { kHead = 0xA0, kLayers = 32 };
    w.Array(0, 4, kHead / 4, 32);
    U32 from = kHead;
    for (int layer = 0; layer < kLayers && w.Good(); layer++) {
        U32 bytes = w.Word(4 + 4 * layer);
        if (!bytes || !w.Has(from, bytes)) continue;
        w.item = layer;
        U32 to = BoxNode(w, from, 0);
        w.Room(0, 8);
        w.At<U32>(4 + 4 * layer) = w.End() - to;
        from += bytes;
    }
    w.item = -1;
}

// ---- Values without structures ----

void Bounds(Writer& w)
{
    if (!w.Has(0, FileLayout<CollisionBounds>::kSize) || !w.Has(FileLayout<CollisionBounds>::kSize, w.Word(0x1C) * (U64)FileLayout<CollisionBounds::Section>::kSize)) return;
    U32 words = w.size / 4;
    w.Array(0, 4, words, 32);
    w.Bytes(words * 4, w.size - words * 4, 1);
}
void Raw(Writer& w) { w.Bytes(0, w.size, 32); }

// The name of the file that the next chunks are from. It is copied into 256 bytes.
void FileName(Writer& w)
{
    if (w.TextSize(0) > sizeof(((DatabaseFile*)0)->name)) w.Fault(0, "a file name of %u letters", w.TextSize(0) - 1);
    Raw(w);
}
// Pairs of a keyword and a value, then an empty text.
void Settings(Writer& w)
{
    for (U32 at = 0; w.Good() && w.Byte(at);) {
        at += w.TextSize(at);
        at += w.TextSize(at);
    }
    Raw(w);
}

// The words of a cutscene (level/cutscene_player.cpp): a token, then a number or a text. Its reader converts each value.
void CutsceneScript(Writer& w)
{
    enum { kFiller = 0xEE, kMaxText = sizeof(((CutsceneCommand*)0)->stringValue) };
    for (U32 at = 0; at + 4 <= w.size && w.Byte(at) != kFiller && w.Good();) {
        U32 token = w.Word(at);
        const CutsceneTokenDef* def = kCutsceneTokens;
        const CutsceneTokenDef* end = def + sizeof(kCutsceneTokens) / sizeof(kCutsceneTokens[0]);
        while (def != end && (U32)def->token != token) def++;
        if (def == end) { w.Fault(at, "a cutscene has the unknown word %#x", token); break; }
        at += 4;
        if (def->type != kTokenValue_String) { w.Has(at, 4); at += 4; continue; }
        U32 length = w.TextSize(at);
        if (length > kMaxText) w.Fault(at, "a cutscene has a text of %u letters", length - 1);
        at += (length + 3) & ~3;
    }
    Raw(w);
}

// Records of the packed .var files (engine/packed_variables.cpp): a head, then a text, a number or some floats.
void PackedVariables(Writer& w)
{
    enum { kFiller = 0xEE, kFloat = 4, kString = 10, kVector = 11, kMatrix4 = 12, kMatrix3 = 13 };
    w.Room(w.size, 32);
    U32 at = 0;
    while (at + 8 <= w.size && w.Byte(at) != kFiller && w.Good()) {
        U32 head = w.Word(at);
        U32 heads = head == 0 ? 2 : 1;
        w.Copy(at, at, 4, heads);
        at += heads * 4;
        U32 type = head >> 16;
        if (head < 2 || type == kString) {           // names of files and contexts, strings
            U32 bytes = (w.TextSize(at) + 3) & ~3;
            if (!w.Has(at, bytes)) break;
            w.Copy(at, at, 1, bytes);
            at += bytes;
        } else {
            if (type < kFloat || type > kMatrix3) { w.Fault(at - 4, "a variable of the unknown type %u", type); break; }
            U32 words = type == kVector ? 3 : type == kMatrix4 ? 16 : type == kMatrix3 ? 9 : 1;
            if (!w.Has(at, words * 4)) break;
            w.Copy(at, at, 4, words);
            at += words * 4;
        }
    }
    if (at < w.size) w.Copy(at, at, 1, w.size - at);
}

struct Kind {
    int type;
    void (*convert)(Writer& w);
    bool bigEndian;
    const char* name;
};
const Kind kKinds[] = {
#define BIG(type, convert, name) { type, convert, true, name },
#define LITTLE(type, convert, name) { type, convert, false, name },
    BIG(kChunkModels22, Models, "models")
    BIG(kChunkModels23, Models, "models")
    LITTLE(kChunkAiScript, Script, "a script")
    LITTLE(kChunkAnimScript, Script, "an animation script")
    BIG(kChunkInstances, Instances, "instances")
    BIG(kChunkEmitterDefs, RecordTable<EmitterDef>, "emitters")
    BIG(kChunkParticles, Particles, "particles")
    BIG(kChunkEffects, Effects, "effects")
    BIG(kChunkMaterials, Materials, "materials")
    BIG(kChunkSceneTree, Scene, "the scene tree")
    BIG(kChunkPartitionVolumes, Volumes, "partition volumes")
    BIG(kChunkSwooshes, Swooshes, "swooshes")
    BIG(kChunkSwooshGenerators, RecordTable<SwooshGeneratorDef>, "swoosh generators")
    BIG(kChunkTextures, Textures, "textures")
    BIG(kChunkTextures86, Textures, "textures")
    BIG(kChunkSurfaceTypes, Names, "names of surfaces")
    BIG(kChunkEmitterNames, Names, "names of emitters")
    BIG(kChunkEffectNames, Names, "names of effects")
    BIG(kChunkParticleNames, Names, "names of particles")
    BIG(kChunkSwooshNames, Names, "names of swooshes")
    BIG(kChunkSwooshGeneratorNames, Names, "names of swoosh generators")
    BIG(kChunkAnimatedTexture, AnimatedTexture, "an animated texture")
    BIG(kChunkLevelEmitters, LevelEmitters, "the emitters of the level")
    LITTLE(kChunkKeyCurves, Curves, "cutscene curves")
    LITTLE(kChunkAnimations, Animations, "animations")
    BIG(kChunkMirrorTable, Mirror, "the mirror table")
    BIG(kChunkMirrorGroups, MirrorGroups, "the mirror groups")
    BIG(kChunkLights, RecordTable<Light>, "lights")
    BIG(kChunkNamedPoints, Points, "named points")
    BIG(kChunkPaths, Paths, "paths")
    BIG(0x210, Unknown, "a table that the game does not use")
    LITTLE(kDataTerrainMesh, Terrain, "the terrain")
    LITTLE(kDataStaticBoxes, StaticBoxes, "collision boxes")
    LITTLE(kDataCollisionBounds, Bounds, "the bounds of the level")
    BIG(kChunkPackedVariables, PackedVariables, "variables")
    BIG(kChunkSoundBank, Bank, "a sound bank")
    BIG(kChunkEnvSounds, RecordTable<EnvSoundDef>, "sounds of the level")
    BIG(kChunkEnvZones, RecordTable<EnvZoneDef>, "sound zones")
    BIG(kChunkLightGlows, RecordTable<LightGlowRecord>, "lamp glows")
    BIG(kChunkWaterSurfaces, RecordTable<WaterPoolRecord>, "water surfaces")
    BIG(kChunkTextureAnimations, Settings, "texture movements")
    BIG(kChunkDatabase, FileName, "the name of a file")
    LITTLE(kChunkCutsceneScript, CutsceneScript, "a cutscene")
    // No types in the data: the readers convert each value (game/files/property_stream.cpp).
    BIG(kChunkLevelSettings, Raw, "level settings")
    BIG(kChunkFile, Raw, "a text file")
    BIG(kChunkXml, Raw, "an XML text")
#undef BIG
#undef LITTLE
};
const Kind* FindKind(int type)
{
    for (const Kind& kind : kKinds) if (kind.type == type) return &kind;
    return 0;
}

struct Block {
    Block* next;
    char* data;
};

// How many items of a type the loader of `chunk` finds, as it looks for them (FindTable in game/files.h).
U32 ItemsLoaded(int type, DatabaseChunk* chunk)
{
    const char* name = Database__GetChunkName(chunk);
    char* found = 0;
    switch (type) {
    case kChunkTextures: {
        TextureSet* set = TextureMgr__GetCurrentSet();
        return set ? set->count : 0;
    }
    case kLevelMaterials:
        if (gDataPath.database) found = dblFindSection(kChunkMaterials, name, gDataPath.database, 0);
        break;
    case kChunkModels22:
        found = Database__FindInCurrentFile(kChunkModels22, name, 0);
        if (!found) found = Database__FindInCurrentFile(kChunkModels23, name, 0);
        break;
    case kChunkSceneTree: {
        U32 children = 0;
        SceneNode* root = (SceneNode*)Database__FindInCurrentFile(kChunkSceneTree, name, 0);
        for (SceneNode* node = root ? root->child : 0; node; node = node->next) children++;
        return children;
    }
    default:
        found = Database__FindInCurrentFile(type, name, 0);
    }
    return found ? ((DatabaseTable*)found)->count : 0;
}

void Report(const std::string& what)
{
    std::string message = "The game data in " + what + ".\n"
        "The disc image is damaged, or it is of another version of the game. Saved games are not affected.\n"
        "Use a complete image of the USA version (G2FE78) that you made from your own disc.\n";
    if (gChunkFault) { gChunkFault(message.c_str()); return; }
    fputs(message.c_str(), stderr);
    _exit(1);
}
void Report(DatabaseFile* owner, DatabaseChunk* chunk, const std::string& fault)
{
    const char* name = Chunk__TypeName(chunk->type);
    DatabaseFile* inner = gDBFileMgr.currentFile;
    char type[32];
    snprintf(type, sizeof(type), "chunk type %#x", chunk->type);
    Report(owner->name + (inner && inner != owner ? std::string(" (") + inner->name + ")" : "") + " cannot be read: " + (name ? std::string(name) + ", " : "") + type + ", " + fault);
}
}

std::string Database__FindFault(const char* data, U32 size)
{
    enum { kVersion = 0x100 };
    DatabaseHeader head;
    char text[160];
    if (size < sizeof(head)) return "it has no head";
    U32 at = strtoul(std::string(data, 8).c_str(), 0, 10);          // a text can be in front
    if (at > size - sizeof(head)) return "its head would be behind its end";
    memcpy(&head, data + at, sizeof(head));
    if (memcmp(head.magic, "DB", 3) && memcmp(head.magic, "GCN", 4)) return "it is not a database";
    bool swap = head.version != kVersion;
    auto word = [&](U32 v) { return swap ? __builtin_bswap32(v) : v; };
    auto half = [&](U16 v) { return swap ? __builtin_bswap16(v) : v; };
    if (word(head.version) != kVersion) {
        snprintf(text, sizeof(text), "it has the version %#x, the game reads %#x", head.version, kVersion);
        return text;
    }
    at += sizeof(head);
    U32 count = word(head.chunkCount);
    for (U32 i = 0; i < count; i++) {
        enum { kSmallest = 0xA };
        DatabaseChunk chunk;
        U32 left = size - at, bytes = 0;
        if (left >= kSmallest) {
            memcpy(&chunk, data + at, kSmallest);
            int flags = half(chunk.flags);
            bytes = flags & kChunkAligned ? (flags & kChunkNamed ? 0x40 : 0x20) : (flags & kChunkNamed ? 0x2A : kSmallest);
        }
        if (!bytes || bytes > left || word(chunk.size) > left - bytes) {
            snprintf(text, sizeof(text), "it ends inside chunk %u of %u", i + 1, count);
            return text;
        }
        at += bytes + word(chunk.size);
    }
    return "";
}

void Database__ReportMissingItem(const DatabaseTable* table, int index)
{
    char text[120];
    snprintf(text, sizeof(text), "a loaded file has a table of %d items, and item %d of it is wanted", table->count, index);
    Report(text);
}

void Database__CheckFile(const char* name, const char* data, int size)
{
    std::string fault = Database__FindFault(data, size);
    if (!fault.empty()) Report(std::string(name) + " cannot be read: " + fault);
}

const char* Chunk__TypeName(int type)
{
    const Kind* kind = FindKind(type);
    return kind ? kind->name : 0;
}

ConvertedChunk Chunk__Convert(int type, const char* data, U32 size)
{
    ConvertedChunk result;
    const Kind* kind = FindKind(type);
    if (!kind) {
        result.fault = "no file of the game has chunks of this type";
        return result;
    }
    Writer w(data, size, kind->bigEndian);
    kind->convert(w);
    result.fault = w.fault;
    if (!w.Good()) return result;
    result.data.swap(w.out);
    result.runs.swap(w.runs);
    result.uses.swap(w.uses);
    return result;
}

char* Chunk__ToHost(DatabaseFile* owner, DatabaseChunk* chunk, const char* data)
{
    ConvertedChunk converted;
    int left = gDBFileMgr.available;
    if (data == gDBFileMgr.cur && (left < 0 || (U32)chunk->size > (U32)left)) {
        char text[128];
        snprintf(text, sizeof(text), "it should have %u bytes, but the file ends after %d", (U32)chunk->size, left > 0 ? left : 0);
        converted.fault = text;
    } else {
        converted = Chunk__Convert(chunk->type, data, chunk->size);
        for (const ChunkUse& use : converted.uses) {
            U32 count = ItemsLoaded(use.type, chunk);
            if (use.number < count) continue;
            char text[160];
            const char* name = use.type == kChunkSceneTree ? "branches of the scene tree" : use.type == kLevelMaterials ? "materials of the level" : Chunk__TypeName(use.type);
            snprintf(text, sizeof(text), "at %#x, in item %d: number %u is used, but there are %u %s", use.at, use.item, use.number, count, name);
            converted.fault = text;
            break;
        }
    }
    if (!converted.fault.empty()) {
        Report(owner, chunk, converted.fault);
        chunk->type = kChunkSkipped;            // somebody handles faults and wants to go on: the loader finds an empty chunk
    } else if (gChunkConverted) {
        gChunkConverted(chunk, data, converted.runs.data(), converted.runs.size());
    }
    Block* block = (Block*)MemAlloc(sizeof(Block), 8);
    block->data = (char*)MemAlloc(converted.data.size(), 32);
    if (converted.data.size()) memcpy(block->data, converted.data.data(), converted.data.size());
    block->next = (Block*)owner->blocks;
    owner->blocks = block;
    chunk->size = converted.data.size();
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
