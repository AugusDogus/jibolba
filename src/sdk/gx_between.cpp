#include "gx_between.h"
#include "gx_look.h"
#include "../include/port/between.h"        // by its place: the folder also has headers with names of Aurora
#include <dolphin/gx.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory>
#include <vector>

// Aurora collects the commands here. While no picture is open it does nothing with them.
namespace aurora::gx::fifo {
const uint8_t* get_buffer_data();
uint32_t get_buffer_size();
void clear_buffer();
}

int gBetweenOn;

namespace {
using aurora::gx::fifo::get_buffer_data;
using aurora::gx::fifo::get_buffer_size;

// A camera that turns or moves more in one picture has jumped, and so has a thing that moves more. In units of the game: Tak is about 2 high.
constexpr double kMostTurn = 25, kMostCameraMove = 12, kMostMove = 6, kMostVertexMove = 4, kMostQuadMove = 3;
// Some cuts of the cutscenes are smaller (17 degrees, or 3 units). They start from a camera that stood still, which no camera of the game does so fast by itself.
constexpr bool IsSudden(double now, double before, double least) { return now > least && now > 4 * before + least / 3; }
constexpr double kSuddenTurn = 5, kSuddenMove = 1.5;
// What the player himself turns by mouse does not count for these. Beyond this nobody can say in which direction it went.
constexpr double kMostTurned = 120;
constexpr float kMostOnScreen = 0.06f;      // of a quad on the screen, which is 1 wide
constexpr float kMostScroll = 0.1f;         // of a texture

// ---- Matrices of the game: row vectors, so a * b does a first ----
struct Matrix {
    double m[4][4];
    static Matrix From(const float* f) { Matrix r; for (int i = 0; i < 16; i++) r.m[i / 4][i % 4] = f[i]; return r; }
};
Matrix operator*(const Matrix& a, const Matrix& b)
{
    Matrix r;
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
    return r;
}
double Dot(const double* a, const double* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
void Cross(const double* a, const double* b, double* to)
{
    to[0] = a[1] * b[2] - a[2] * b[1];
    to[1] = a[2] * b[0] - a[0] * b[2];
    to[2] = a[0] * b[1] - a[1] * b[0];
}
// Of a matrix without perspective. Its three axes are the rows.
bool Invert(const Matrix& a, Matrix* to)
{
    double c[3][3];
    Cross(a.m[1], a.m[2], c[0]);
    Cross(a.m[2], a.m[0], c[1]);
    Cross(a.m[0], a.m[1], c[2]);
    double d = Dot(a.m[0], c[0]);
    if (fabs(d) < 1e-12) return false;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) to->m[i][j] = c[j][i] / d;
    for (int j = 0; j < 3; j++) to->m[3][j] = -(a.m[3][0] * to->m[0][j] + a.m[3][1] * to->m[1][j] + a.m[3][2] * to->m[2][j]);
    to->m[0][3] = to->m[1][3] = to->m[2][3] = 0;
    to->m[3][3] = 1;
    return true;
}
double Distance(const double* a, const double* b) { double d[3] = { a[0] - b[0], a[1] - b[1], a[2] - b[2] }; return sqrt(Dot(d, d)); }

// Halfway of a turn, for two matrices whose axes are of length 1 at right angles, also in a mirror: the mean of both, and from there to the nearest such matrix.
// The place of the result is the mean as well.
void HalfwayOfTurn(const Matrix& a, const Matrix& b, Matrix* to)
{
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) to->m[i][j] = (a.m[i][j] + b.m[i][j]) / 2;
    for (int round = 0; round < 12; round++) {
        double s[3][3], n[3][3], off = 0;
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) off = fmax(off, fabs((s[i][j] = Dot(to->m[i], to->m[j])) - (i == j)));
        if (off < 1e-9) break;
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) n[i][j] = 1.5 * to->m[i][j] - 0.5 * (s[i][0] * to->m[0][j] + s[i][1] * to->m[1][j] + s[i][2] * to->m[2][j]);
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) to->m[i][j] = n[i][j];
    }
}

// The same for a thing, whose axes have a length. It turns about `pivot`, a point in its own space, which itself moves in a straight line. If it turns so far
// that nobody can say in which direction, it has its new turn already.
const float kOrigin[3] = {};
Matrix Halfway(const float* a, const float* b, const float* pivot = kOrigin)
{
    Matrix x, y, to;
    double length[3];
    bool straight = true;
    for (int i = 0; i < 3; i++) {
        double la = 0, lb = 0;
        for (int j = 0; j < 3; j++) { la += double(a[i * 4 + j]) * a[i * 4 + j]; lb += double(b[i * 4 + j]) * b[i * 4 + j]; }
        la = sqrt(la); lb = sqrt(lb);
        length[i] = (la + lb) / 2;
        straight &= la > 1e-6 && lb > 1e-6;
        for (int j = 0; j < 4; j++) { x.m[i][j] = straight ? a[i * 4 + j] / la : 0; y.m[i][j] = straight ? b[i * 4 + j] / lb : 0; }
    }
    for (int j = 0; j < 4; j++) x.m[3][j] = y.m[3][j] = j == 3;
    for (int i = 0; i < 3; i++) straight &= fabs(Dot(x.m[i], x.m[(i + 1) % 3])) < 0.02 && fabs(Dot(y.m[i], y.m[(i + 1) % 3])) < 0.02;
    if (straight) {
        double turn = Dot(x.m[0], y.m[0]) + Dot(x.m[1], y.m[1]) + Dot(x.m[2], y.m[2]);      // 1 + 2 cos
        if (turn > -0.7) HalfwayOfTurn(x, y, &to);
        else to = y;
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) to.m[i][j] *= length[i];
    } else for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) to.m[i][j] = j == 3 ? 0 : (double(a[i * 4 + j]) + b[i * 4 + j]) / 2;
    for (int j = 0; j < 3; j++) {
        to.m[3][j] = (double(a[12 + j]) + b[12 + j]) / 2;
        for (int i = 0; i < 3; i++) to.m[3][j] += pivot[i] * ((double(a[i * 4 + j]) + b[i * 4 + j]) / 2 - to.m[i][j]);
    }
    to.m[3][3] = 1;
    return to;
}

// ---- What was drawn, by its key: in this picture and in the last one ----
template <class T> class Memory {
    struct Slot { uint64_t key; uint32_t picture; uint32_t item; };
    struct Side {
        std::vector<Slot> slots = std::vector<Slot>(1024);
        std::vector<T> items;
        uint32_t picture = 1;
        T* Find(uint64_t key)
        {
            for (size_t i = key & (slots.size() - 1);; i = (i + 1) & (slots.size() - 1)) {
                if (slots[i].picture != picture) return nullptr;
                if (slots[i].key == key) return &items[slots[i].item];
            }
        }
        void Put(uint64_t key, uint32_t item)
        {
            size_t i = key & (slots.size() - 1);
            while (slots[i].picture == picture) i = (i + 1) & (slots.size() - 1);
            slots[i] = { key, picture, item };
        }
    } sides[2];
    int now = 0;
public:
    T* Before(uint64_t key) { return sides[!now].Find(key); }
    T* Now(uint64_t key) { return sides[now].Find(key); }
    T* Add(uint64_t key, const T& item)
    {
        Side& s = sides[now];
        if ((s.items.size() + 1) * 2 > s.slots.size()) {
            std::vector<Slot> old = std::move(s.slots);
            s.slots.assign(old.size() * 2, Slot());
            for (const Slot& o : old) if (o.picture == s.picture) s.Put(o.key, o.item);
        }
        s.Put(key, (uint32_t)s.items.size());
        s.items.push_back(item);
        return &s.items.back();
    }
    void Next()
    {
        now = !now;
        sides[now].items.clear();
        sides[now].picture++;
    }
    void Clear() { Next(); Next(); }
};
uint64_t Key(uint64_t a, uint64_t b = 0)
{
    uint64_t h = (a ^ (b * 0x9E3779B97F4A7C15ull)) * 0xD6E8FEB86659FD93ull;
    h ^= h >> 32;
    h *= 0xD6E8FEB86659FD93ull;
    return h ^ (h >> 32);
}
uint64_t Key(const void* a, uint64_t b = 0) { return Key((uint64_t)(uintptr_t)a, b); }

struct View { float toView[16]; double turn, move, distance; };     // in degrees and units since the picture before, without what the player has turned; and of the point he turns it about
struct Thing { float toWorld[16]; std::vector<float> bones; };
struct Vertices { const void* data; int count; std::shared_ptr<std::vector<float>> positions; };
struct Quad { float corners[12]; };
struct Texture { float matrix[16]; };
Memory<View> sViews;
Memory<Thing> sThings;
Memory<Vertices> sVertices;
Memory<Quad> sQuads;
Memory<Texture> sTextures;

// ---- The commands, and what differs in the picture in between ----
struct Change { uint32_t at, size, data; };
std::vector<uint8_t> sCommands, sData;
std::vector<Change> sChanges;
std::vector<std::unique_ptr<float[]>> sArrays;      // the commands point to them until both pictures are sent
enum class Part { kSolid, kMoreSolid, kAll };
struct Scene { uint32_t end; Part drawn; float view[4], projection[6]; GxSceneFog fog; };
std::vector<Scene> sScenes;         // where in the commands the solid things of each scene and all of it are drawn, for the Look (gx_look.cpp)
uint32_t sSkipFrom;
bool sMoves, sJump;         // there was a camera or a quad in the last picture as well; a camera has jumped

void Put(uint32_t behind, const void* bytes, uint32_t size)     // `behind`: bytes from the end of the commands so far to the place
{
    sChanges.push_back({ get_buffer_size() - behind, size, (uint32_t)sData.size() });
    sData.insert(sData.end(), (const uint8_t*)bytes, (const uint8_t*)bytes + size);
}
void PutFloats(uint32_t behind, const float* values, int count)
{
    uint32_t words[16];
    memcpy(words, values, count * 4);
    for (int i = 0; i < count; i++) words[i] = __builtin_bswap32(words[i]);
    Put(behind, words, count * 4);
}
float FloatBehind(uint32_t behind)
{
    uint32_t word;
    memcpy(&word, get_buffer_data() + get_buffer_size() - behind, 4);
    word = __builtin_bswap32(word);
    float value;
    memcpy(&value, &word, 4);
    return value;
}
float* NewArray(size_t floats) { sArrays.emplace_back(new float[floats]); return sArrays.back().get(); }

// The first three columns of a matrix, as rows: what GX takes.
void Columns(const Matrix& a, float* to) { for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) to[i * 4 + j] = (float)a.m[j][i]; }
// The matrix for normals: the inverse, turned over; `to` has 3 rows of 3.
void Normals(const Matrix& a, float* to)
{
    Matrix inverse;
    if (!Invert(a, &inverse)) inverse = a;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) to[i * 3 + j] = (float)inverse.m[i][j];
}

// ---- The present camera and thing ----
bool sInView, sViewMoves;
double sTurned, sDistance;          // of Between__Turned
uint64_t sViewKey;
Matrix sHalfView, sFromReal;        // world to the halfway camera; from the real camera to that one
enum class Next { kStands, kPlaced, kOnScreen } sNext;
Matrix sHalfWorld;                  // of the thing that was placed last, with Next::kPlaced or for its bones
uint64_t sThingKey;
bool sThingMoves;
struct { const float* array; uint32_t size; uint8_t stride; } sSet[kBetween_ArrayKinds];
Matrix sHalfTexture;                // world to the texture of the present projector
struct HalfQuad { const float* at; float corners[12]; };
std::vector<HalfQuad> sHalfQuads;

// Halfway between the last picture and this for a thing in the present view. Returns whether it has moved.
bool HalfWorldOf(const void* thing, const float* toWorld, Matrix* half, uint64_t* key)
{
    *key = Key(thing, sViewKey);
    if (!sThings.Now(*key)) {
        Thing now;
        memcpy(now.toWorld, toWorld, sizeof(now.toWorld));
        sThings.Add(*key, now);
    }
    Thing* before = sThings.Before(*key);
    if (before && memcmp(before->toWorld, toWorld, sizeof(before->toWorld))) {
        const float* p = before->toWorld;
        double moved = sqrt(double(p[12] - toWorld[12]) * (p[12] - toWorld[12]) + double(p[13] - toWorld[13]) * (p[13] - toWorld[13]) + double(p[14] - toWorld[14]) * (p[14] - toWorld[14]));
        if (moved < kMostMove) { *half = Halfway(p, toWorld); return true; }
    }
    *half = Matrix::From(toWorld);
    return false;
}
}

extern "C" {
void Between__BeginView(const void* key, const float* worldToView, int isCamera)
{
    sInView = true;
    int nth = 0;                    // a mirror shows the same scene once more
    while (sViews.Now(Key(key, nth))) nth++;
    sViewKey = Key(key, nth);
    View now;
    memcpy(now.toView, worldToView, sizeof(now.toView));
    now.turn = now.move = 0;
    now.distance = sDistance;
    const View* before = sViews.Before(sViewKey);
    View* added = sViews.Add(sViewKey, now);
    if (!before) added->turn = added->move = 1e9;       // not known: nothing after this is sudden
    Matrix real = Matrix::From(worldToView), eye, eyeBefore, halfEye;
    sHalfView = real;
    sFromReal = Matrix{ { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } } };
    sViewMoves = false;
    sNext = Next::kStands;
    if (isCamera && before) sMoves = true;
    if (!before || !memcmp(before->toView, worldToView, sizeof(now.toView))) return;
    if (!Invert(real, &eye) || !Invert(Matrix::From(before->toView), &eyeBefore)) return;
    double cosine = (Dot(eye.m[0], eyeBefore.m[0]) + Dot(eye.m[1], eyeBefore.m[1]) + Dot(eye.m[2], eyeBefore.m[2]) - 1) / 2;
    double turn = acos(fmax(-1, fmin(1, cosine))) * (180 / M_PI);
    double move = Distance(eye.m[3], eyeBefore.m[3]);
    const bool turnedByHand = isCamera && sTurned > 0;
    const double nearer = before->distance - sDistance;
    if (turnedByHand) {
        if (turn > kMostTurned) { sJump = true; return; }
        turn = fmax(0, turn - sTurned);
        move = fmax(0, move - 2 * fmax(sDistance, before->distance) * sin(fmin(sTurned, 180) * (M_PI / 360)) - fabs(nearer));
    }
    added->turn = turn;
    added->move = move;
    if (turn > kMostTurn || move > kMostCameraMove || (isCamera && (IsSudden(turn, before->turn, kSuddenTurn) || IsSudden(move, before->move, kSuddenMove)))) {
        if (isCamera) sJump = true;
        return;
    }
    HalfwayOfTurn(eyeBefore, eye, &halfEye);
    if (turnedByHand && sDistance > 0 && before->distance > 0) {
        // On the arc and not straight across it. When a wall has brought the camera nearer, at once, or it would be in the wall.
        const double distance = nearer > 0.5 ? sDistance : (sDistance + before->distance) / 2;
        for (int j = 0; j < 3; j++)
            halfEye.m[3][j] = (eye.m[3][j] - eye.m[2][j] * sDistance + eyeBefore.m[3][j] - eyeBefore.m[2][j] * before->distance) / 2 + halfEye.m[2][j] * distance;
    }
    if (!Invert(halfEye, &sHalfView)) { sHalfView = real; return; }
    sFromReal = eye * sHalfView;
    sViewMoves = true;
}
void Between__EndView() { sInView = false; }
void Between__Turned(float degrees, float distance) { sTurned = degrees; sDistance = distance; }

void Between__Place(const void* thing, const float* toWorld)
{
    if (!sInView) return;
    sThingMoves = HalfWorldOf(thing, toWorld, &sHalfWorld, &sThingKey);
    sNext = Next::kPlaced;
}
void Between__PlaceOnScreen() { sNext = Next::kOnScreen; }

void Between__ModelLoaded(const float* toView)
{
    Next next = sNext;
    sNext = Next::kStands;
    if (!sInView || next == Next::kOnScreen || (!sViewMoves && !(next == Next::kPlaced && sThingMoves))) return;
    Matrix half = next == Next::kPlaced ? sHalfWorld * sHalfView : Matrix::From(toView) * sFromReal;
    float position[12], normal[9];
    Columns(half, position);
    Normals(half, normal);
    // Each load has a byte and a word in front.
    PutFloats(9 * 4 + 5 + 12 * 4, position, 12);
    PutFloats(9 * 4, normal, 9);
}

void Between__Bones(const float* bones, int stride, int count, const float* joints, int jointStride, const float* environment)
{
    for (int i = kBetween_BonePositions; i <= kBetween_BoneEnvironment; i++) sSet[i].array = nullptr;
    if (!sInView) return;
    auto bone = [&](int i) { return (const float*)((const char*)bones + i * stride); };
    Thing* now = sThings.Now(sThingKey);
    if (now->bones.empty()) {
        now->bones.resize(count * 16);
        for (int i = 0; i < count; i++) memcpy(&now->bones[i * 16], bone(i), 64);
    }
    Thing* before = sThings.Before(sThingKey);
    bool bend = before && before->bones.size() == size_t(count) * 16 && memcmp(before->bones.data(), now->bones.data(), count * 64);
    if (!bend && !sThingMoves && !sViewMoves) return;
    Matrix toView = sHalfWorld * sHalfView, surroundings;
    if (environment) surroundings = Matrix::From(environment);
    float* positions = NewArray(count * 12);
    float* normals = NewArray(count * 9);
    float* reflections = environment ? NewArray(count * 12) : nullptr;
    for (int i = 0; i < count; i++) {
        const float* joint = (const float*)((const char*)joints + i * jointStride);
        Matrix m = (bend ? Halfway(&before->bones[i * 16], bone(i), joint) : Matrix::From(bone(i))) * toView;
        Columns(m, positions + i * 12);
        Normals(m, normals + i * 9);
        if (!environment) continue;
        m.m[3][0] = m.m[3][1] = m.m[3][2] = 0;
        Columns(m * surroundings, reflections + i * 12);
    }
    sSet[kBetween_BonePositions] = { positions, uint32_t(count * 48), 48 };
    sSet[kBetween_BoneNormals] = { normals, uint32_t(count * 36), 36 };
    sSet[kBetween_BoneEnvironment] = { reflections, uint32_t(count * 48), 48 };
}

void Between__ArraySet(int kind)
{
    if (!sSet[kind].array) return;
    // The end of GXSetArray: the address (8 bytes), the length (4), the byte order (1), then a register load of 6 bytes whose last one is the stride.
    uint64_t address = __builtin_bswap64((uint64_t)(uintptr_t)sSet[kind].array);
    uint32_t size = __builtin_bswap32(sSet[kind].size);
    Put(6 + 1 + 4 + 8, &address, 8);
    Put(6 + 1 + 4, &size, 4);
    Put(1, &sSet[kind].stride, 1);
    sSet[kind].array = nullptr;
}

void Between__Vertices(const void* buffer, const void* data, int count, int stride)
{
    sSet[kBetween_Vertices].array = nullptr;
    if (!sInView) return;
    uint64_t key = Key(buffer);
    Vertices* before = sVertices.Before(key);
    Vertices* now = sVertices.Now(key);
    if (!now || now->data != data) {
        Vertices v = { data, count, nullptr };
        if (before && before->data == data && before->count == count) v.positions = before->positions;
        else {
            v.positions = std::make_shared<std::vector<float>>(count * 3);
            for (int i = 0; i < count; i++) memcpy(&(*v.positions)[i * 3], (const char*)data + i * stride, 12);
        }
        if (now) *now = v;
        else now = sVertices.Add(key, v);
    }
    if (!before || before->count != count || before->positions == now->positions) return;
    float* half = NewArray(count * 3);
    const float* a = before->positions->data(), *b = now->positions->data();
    float most = 0;
    for (int i = 0; i < count * 3; i++) {
        most = fmaxf(most, fabsf(a[i] - b[i]));
        half[i] = (a[i] + b[i]) * 0.5f;
    }
    if (most < kMostVertexMove) sSet[kBetween_Vertices] = { half, uint32_t(count * 12), 12 };
}

void Between__Quad(const void* thing, const float* corners, int movesAsOne)
{
    uint64_t key = Key(thing, movesAsOne);
    if (!sQuads.Now(key)) {
        Quad now;
        memcpy(now.corners, corners, sizeof(now.corners));
        sQuads.Add(key, now);
    }
    const Quad* before = sQuads.Before(key);
    if (!before || !memcmp(before->corners, corners, sizeof(before->corners))) return;
    const float* p = before->corners;
    HalfQuad half;
    half.at = corners;
    if (movesAsOne) {
        double moved = 0;
        for (int j = 0; j < 3; j++) {
            float shift = ((p[j] + p[6 + j]) - (corners[j] + corners[6 + j])) * 0.5f;       // from its middle to the one before
            moved += shift * shift;
            for (int i = 0; i < 4; i++) half.corners[i * 3 + j] = corners[i * 3 + j] + shift * 0.5f;
        }
        if (moved > kMostQuadMove * kMostQuadMove) return;
    } else {
        for (int i = 0; i < 12; i++) {
            if (fabsf(p[i] - corners[i]) > kMostOnScreen) return;
            half.corners[i] = (p[i] + corners[i]) * 0.5f;
        }
    }
    sHalfQuads.push_back(half);
}

void Between__Stream(const float* positions, int count)
{
    sSet[kBetween_Vertices].array = nullptr;
    float* half = nullptr;
    for (const HalfQuad& q : sHalfQuads) {
        if (q.at < positions || q.at + 12 > positions + count * 3) continue;
        if (!half) {
            half = NewArray(count * 3);
            memcpy(half, positions, count * 12);
        }
        memcpy(half + (q.at - positions), q.corners, sizeof(q.corners));
    }
    sHalfQuads.clear();
    if (half) sMoves = true;
    if (half) sSet[kBetween_Vertices] = { half, uint32_t(count * 12), 12 };
}

void Between__TextureLoaded(const void* thing, int layer, const float* matrix)
{
    uint64_t key = Key(thing, Key(sViewKey, layer + 1));
    if (!sTextures.Now(key)) {
        Texture now;
        memcpy(now.matrix, matrix, sizeof(now.matrix));
        sTextures.Add(key, now);
    }
    const Texture* before = sTextures.Before(key);
    if (!before || !memcmp(before->matrix, matrix, sizeof(before->matrix))) return;
    Matrix half;
    for (int i = 0; i < 16; i++) {
        float moved = matrix[i] - before->matrix[i];
        if (i == 12 || i == 13) moved -= roundf(moved);     // a texture that scrolls starts anew after its whole length
        if (!(fabsf(moved) < kMostScroll)) return;
        half.m[i / 4][i % 4] = matrix[i] - moved * 0.5;
    }
    float loaded[12];
    Columns(half, loaded);
    PutFloats(12 * 4, loaded, 12);
}

void Between__BeginProjector(const void* key, const float* worldToTexture)
{
    sHalfTexture = Matrix::From(worldToTexture);
    if (!key) return;
    const View* now = sViews.Now(Key(key, 0));
    const View* before = sViews.Before(Key(key, 0));
    Matrix real, half, back;
    if (!now || !before || !Invert(Matrix::From(now->toView), &back)) return;
    Matrix a, b;
    if (!Invert(Matrix::From(before->toView), &a) || Distance(a.m[3], back.m[3]) > kMostCameraMove) return;
    HalfwayOfTurn(a, back, &b);
    if (Invert(b, &half)) sHalfTexture = half * (back * sHalfTexture);
}
void Between__ProjectorLoaded(const void* thing, const float* toWorld)
{
    if (!sInView) return;
    Matrix world;
    uint64_t key;
    HalfWorldOf(thing, toWorld, &world, &key);
    float loaded[12];
    Columns(world * sHalfTexture, loaded);
    PutFloats(12 * 4, loaded, 12);
}

void Between__LightLoaded(int turnsOnly)
{
    if (!sInView || !sViewMoves) return;
    double p[3];
    float half[3];
    for (int i = 0; i < 3; i++) p[i] = FloatBehind(24 - i * 4);     // the place, with the direction behind it
    for (int i = 0; i < 3; i++) half[i] = float(p[0] * sFromReal.m[0][i] + p[1] * sFromReal.m[1][i] + p[2] * sFromReal.m[2][i] + (turnsOnly ? 0 : sFromReal.m[3][i]));
    PutFloats(24, half, 3);
}

void Between__BeginSkip() { sSkipFrom = get_buffer_size(); }
void Between__EndSkip()
{
    uint32_t size = get_buffer_size() - sSkipFrom;
    if (!size) return;
    sChanges.push_back({ sSkipFrom, size, (uint32_t)sData.size() });
    sData.resize(sData.size() + size);          // 0 is a command that does nothing
}

static void KeepPlace(Part drawn, const float* view, const float* projection, const GxSceneFog& fog)
{
    GXFlush();
    Scene s;
    s.end = get_buffer_size();
    s.drawn = drawn;
    s.fog = fog;
    memcpy(s.view, view, sizeof(s.view));
    memcpy(s.projection, projection, sizeof(s.projection));
    sScenes.push_back(s);
}
void Gx__SolidDrawn(const float* view, const float* projection, const GxSceneFog* fog, int again)
{
    if (gBetweenOn) KeepPlace(again ? Part::kMoreSolid : Part::kSolid, view, projection, *fog);
    else gx_look::SolidDrawn(view, projection, *fog, again);
}
void Gx__SceneDrawn(const float* view, const float* projection)
{
    if (gBetweenOn) KeepPlace(Part::kAll, view, projection, GxSceneFog());
    else gx_look::SceneDrawn(view, projection);
}
}

namespace gx_between {

void Begin()
{
    sCommands.clear();
    sChanges.clear();
    sData.clear();
    sArrays.clear();
    sHalfQuads.clear();
    sScenes.clear();
    sMoves = sJump = false;
    gBetweenOn = 1;
}

bool End()
{
    gBetweenOn = 0;
    sInView = false;
    GXFlush();
    sCommands.assign(get_buffer_data(), get_buffer_data() + get_buffer_size());
    aurora::gx::fifo::clear_buffer();
    sViews.Next();
    sThings.Next();
    sVertices.Next();
    sQuads.Next();
    sTextures.Next();
    return sMoves && !sJump && !sChanges.empty();
}

void Swap()
{
    for (const Change& c : sChanges) for (uint32_t i = 0; i < c.size; i++) std::swap(sCommands[c.at + i], sData[c.data + i]);
}
void SendReal()
{
    uint32_t sent = 0;
    for (const Scene& s : sScenes) {
        gx_main::Commands(&sCommands[sent], s.end - sent);
        sent = s.end;
        if (s.drawn == Part::kAll) gx_look::SceneDrawn(s.view, s.projection);
        else gx_look::SolidDrawn(s.view, s.projection, s.fog, s.drawn == Part::kMoreSolid);
    }
    gx_main::Commands(sCommands.data() + sent, sCommands.size() - sent);
}
void SendBetween()
{
    Swap();
    SendReal();
    Swap();
}
void Forget()
{
    sViews.Clear();
    sThings.Clear();
    sVertices.Clear();
    sQuads.Clear();
    sTextures.Clear();
}
}
