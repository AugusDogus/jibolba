#include "nav.h"
#include "player.h"
#include "game/functions.h"
#include "game/avatar.h"
#include "game/query.h"
#include "game/surface_types.h"
#include "game/water.h"
#include "game/world.h"
#include <algorithm>
#include <math.h>
#include <queue>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <signal.h>
#include <unistd.h>
#include <vector>

namespace {
enum { kMostCells = 1 << 19, kMostPoints = 1 << 20, kLayers = 8 };
// He walks up slopes of 70 degrees, but over no step higher than 0.1 (the avatar's tuning): that takes a jump.
const float kFar = 1e6f, kSlope = 2.7f, kFlattest = 0.36f, kFeet = 0.13f, kJumpUp = 2.5f, kJumpFar = 8.5f;     // up: 1.1 by a double jump, the rest by pulling himself up
struct Point { float y, slope, cost; int next; short x, z; unsigned char surface, jump, edge, wet; };
struct Map {
    float x0, z0, cell;
    int w, h, points, start;
    Vec3f goal;
    int first[kMostCells + 1];
    Point point[kMostPoints];
} *sMap;
bool sThere;

struct Ray {
    CQueryLine query;
    Ray()
    {
        query.excludeMask = Flags(0x0A000000);
        query.ignoreActor = gWorld->players[0];
        query.GetRay().SetSides(kRayHitFront);
        query.GetRay().SetMode(kRayNearest);
    }
    bool Cast(const Vec3f& from, const Vec3f& to, RayHit& hit)
    {
        query.GetRay().SetSegment(from, to);
        gCollision->pool.Rewind();
        return hit.Fill(query.GetRay(), gCollision->Find(&query)) != 0;
    }
    bool Free(const Vec3f& from, const Vec3f& to) { RayHit hit; return !Cast(from, to, hit); }
};
Vec3f PlaceOf(const Point& p, float up = 0.0f) { return Vec3f(sMap->x0 + p.x * sMap->cell, p.y + up, sMap->z0 + p.z * sMap->cell); }

// He swims there, at half the speed.
unsigned char IsWet(const Vec3f& ground)
{
    Segment line;
    WaterHit hit;
    line.a = line.b = ground;
    line.a.y += 6.0f;
    return gWater && Water__CastSegment(gWater, &line, &hit, 0) && hit.pos.y > ground.y + 0.7f;
}
void FindGround(float top, float bottom)
{
    Ray ray;
    Map& m = *sMap;
    m.points = 0;
    for (int z = 0; z < m.h; z++) for (int x = 0; x < m.w; x++) {
        m.first[z * m.w + x] = m.points;
        Vec3f from(m.x0 + x * m.cell, top, m.z0 + z * m.cell), to(from.x, bottom, from.z);
        RayHit hit;
        for (int i = 0; i < kLayers && m.points < kMostPoints && ray.Cast(from, to, hit); i++) {
            m.point[m.points++] = { hit.pos.y, hit.normal.y, kFar, -1, (short)x, (short)z, hit.surface, 0, 0, IsWet(hit.pos) };
            from.y = hit.pos.y - 0.3f;
            if (from.y <= bottom) break;
        }
    }
    m.first[m.w * m.h] = m.points;
    // Beside a drop he slips off easily: how many of the eight places around have no ground at about the same height.
    for (int i = 0; i < m.points; i++) {
        Point& p = m.point[i];
        for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
            int x = p.x + dx, z = p.z + dz;
            bool ground = false;
            if (x >= 0 && z >= 0 && x < m.w && z < m.h) for (int k = m.first[z * m.w + x]; k < m.first[z * m.w + x + 1]; k++) if (m.point[k].y > p.y - 1.5f && m.point[k].y < p.y + 6.0f) ground = true;
            if (!ground) p.edge++;
        }
    }
}

// Does a wall stand between two places at the height of his feet? A slope is none.
bool IsStep(Ray& ray, const Vec3f& a, const Vec3f& b)
{
    RayHit hit;
    return ray.Cast(a, b, hit) && hit.normal.y < kFlattest;
}

void FindWays(const Vec3f& from, const Vec3f& to, float radius, float height)
{
    Map& m = *sMap;
    Ray ray;
    struct Entry { float length; int place, next; bool jump; bool operator>(const Entry& o) const { return length > o.length; } };
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    std::vector<float> promised(m.points, kFar);
    for (int i = 0; i < m.points; i++) {
        Vec3f p = PlaceOf(m.point[i]);
        if (hypotf(p.x - to.x, p.z - to.z) <= radius + m.cell && fabsf(p.y - to.y) <= height && m.point[i].slope > kFlattest) { open.push({ 0.0f, i, -1, false }); promised[i] = 0.0f; }
    }
    // Where he is now: the ground right under him.
    m.start = -1;
    float best = 4.0f;
    for (int i = 0; i < m.points; i++) {
        Vec3f p = PlaceOf(m.point[i]);
        float away = hypotf(p.x - from.x, p.z - from.z) + fabsf(p.y - from.y) * 0.5f;
        if (away < best && m.point[i].slope > kFlattest) { best = away; m.start = i; }
    }
    const int reach = (int)(kJumpFar / m.cell);
    float enough = kFar;
    auto jumpCost = [](float d, float up) { return d * d * 0.6f + 6.0f + (up > 0 ? up * 4.0f : 0.0f) + (d > 5.0f ? (d - 5.0f) * 8.0f : 0.0f); };
    while (!open.empty()) {
        Entry e = open.top();
        open.pop();
        const int n = e.place;
        Point& p = m.point[n];
        if (p.cost < kFar) continue;
        if (e.length > enough) break;
        if (e.next >= 0) {
            const Point& q = m.point[e.next];
            Vec3f a = PlaceOf(p, 1.2f), b = PlaceOf(q, 1.2f);
            bool free;
            if (!e.jump) {
                free = ray.Free(a, b) && !IsStep(ray, PlaceOf(p, kFeet), PlaceOf(q, kFeet));
                if (!free && q.y - p.y <= kJumpUp) {        // a step: perhaps he can jump onto it
                    float cost = q.cost + jumpCost(hypotf(a.x - b.x, a.z - b.z), q.y - p.y);
                    open.push({ cost, n, e.next, true });
                    promised[n] = cost;
                    continue;
                }
            } else {
                float top = (p.y > q.y ? p.y : q.y) + 2.2f;
                Vec3f up(a.x + (b.x - a.x) * 0.3f, top, a.z + (b.z - a.z) * 0.3f);
                free = ray.Free(a, up) && ray.Free(up, b);
            }
            if (!free) { if (promised[n] >= e.length) promised[n] = kFar; continue; }
        }
        p.cost = e.length;
        p.next = e.next;
        p.jump = e.jump;
        if (n == m.start) enough = p.cost * 1.5f + 60.0f;
        for (int dz = -reach; dz <= reach; dz++) for (int dx = -reach; dx <= reach; dx++) {
            int x = p.x + dx, z = p.z + dz;
            if (x < 0 || z < 0 || x >= m.w || z >= m.h) continue;
            float d = sqrtf((float)(dx * dx + dz * dz)) * m.cell;
            if (d > kJumpFar) continue;
            for (int i = m.first[z * m.w + x]; i < m.first[z * m.w + x + 1]; i++) {
                Point& o = m.point[i];
                if (o.cost < kFar || o.slope < kFlattest || i == n) continue;
                float up = p.y - o.y, cost;
                bool walk = abs(dx) <= 1 && abs(dz) <= 1 && fabsf(up) <= kSlope * d;
                if (walk) cost = d + fabsf(up) + 0.35f * o.edge + (o.wet ? d * gNavWet : 0.0f);
                else if (up <= kJumpUp && up > -40.0f && d <= kJumpFar - (up > 0 ? up * 0.7f : 0.0f)) cost = jumpCost(d, up) + (o.wet ? gNavWet : 0.0f);
                else continue;
                cost += p.cost;
                if (cost < promised[i]) { promised[i] = cost; open.push({ cost, i, n, !walk }); }
            }
        }
    }
}
}

float gNavWet = 1.2f;
bool Nav__There() { return sThere; }
void Nav__Forget() { sThere = false; }
void Nav__OwnMap() { sThere = false; sMap = 0; }

bool Nav__Make(const Vec3f& from, const Vec3f& to, float radius, float height, float margin)
{
    sThere = false;
    if (!sMap) {
        void* p = mmap(0, sizeof(Map), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (p == MAP_FAILED) return false;
        sMap = (Map*)p;
    }
    Map& m = *sMap;
    float x1 = std::max(from.x, to.x) + margin, z1 = std::max(from.z, to.z) + margin;
    m.x0 = std::min(from.x, to.x) - margin;
    m.z0 = std::min(from.z, to.z) - margin;
    m.cell = 1.0f;
    while ((x1 - m.x0) / m.cell * ((z1 - m.z0) / m.cell) > kMostCells * 0.8f) m.cell += 0.25f;
    m.w = (int)((x1 - m.x0) / m.cell) + 1;
    m.h = (int)((z1 - m.z0) / m.cell) + 1;
    m.points = 0;
    m.goal = to;
    fflush(0);
    void (*before)(int) = signal(SIGCHLD, SIG_DFL);
    pid_t pid = fork();
    if (!pid) {
        FindGround(std::max(from.y, to.y) + 35.0f, std::min(from.y, to.y) - 40.0f);
        FindWays(from, to, radius, height);
        _exit(0);
    }
    int status = 1;
    if (pid > 0) waitpid(pid, &status, 0);
    signal(SIGCHLD, before);
    if (status) { printf("nav: the process that looks at the ground ended with %d\n", status); return false; }
    sThere = m.start >= 0 && m.point[m.start].cost < kFar;
    if (sThere) printf("nav: %d x %d cells, %d places, the way is %.0f long\n", m.w, m.h, m.points, m.point[m.start].cost);
    else printf("nav: %d x %d cells, %d places, no way%s\n", m.w, m.h, m.points, m.start < 0 ? ", no ground under him" : "");
    return sThere;
}

namespace {
int PlaceNear(const Vec3f& at, float& best)
{
    const Map& m = *sMap;
    int cx = (int)lrintf((at.x - m.x0) / m.cell), cz = (int)lrintf((at.z - m.z0) / m.cell), found = -1;
    best = kFar;
    for (int z = cz - 1; z <= cz + 1; z++) for (int x = cx - 1; x <= cx + 1; x++) {
        if (x < 0 || z < 0 || x >= m.w || z >= m.h) continue;
        for (int i = m.first[z * m.w + x]; i < m.first[z * m.w + x + 1]; i++) {
            const Point& p = m.point[i];
            if (p.cost >= kFar || p.y > at.y + 1.0f || p.y < at.y - 4.0f) continue;
            float away = p.cost + hypotf(at.x - m.x0 - x * m.cell, at.z - m.z0 - z * m.cell) + fabsf(at.y - p.y);
            if (away < best) { best = away; found = i; }
        }
    }
    return found;
}
}

float Nav__Away(const Vec3f& at) { float best; return PlaceNear(at, best) >= 0 ? best : 5000.0f; }

bool Nav__Ground(float atX, float y, float atZ)
{
    if (!sMap || !sMap->points) return true;
    const Map& m = *sMap;
    int x = (int)lrintf((atX - m.x0) / m.cell), z = (int)lrintf((atZ - m.z0) / m.cell);
    if (x < 0 || z < 0 || x >= m.w || z >= m.h) return true;
    for (int i = m.first[z * m.w + x]; i < m.first[z * m.w + x + 1]; i++) if (m.point[i].y < y + 2.0f && m.point[i].y > y - 5.0f && m.point[i].slope > kFlattest) return true;
    return false;
}

bool Nav__Next(const Vec3f& at, float ahead, NavStep& step)
{
    float away;
    int i = sThere ? PlaceNear(at, away) : -1;
    if (i < 0) return false;
    const Map& m = *sMap;
    step.jump = false;
    for (;;) {
        const Point& p = m.point[i];
        Vec3f place = PlaceOf(p);
        float gone = hypotf(place.x - at.x, place.z - at.z);
        step.to = place;
        if (p.next < 0) { step.to = m.goal; return true; }
        const Point& q = m.point[p.next];
        if (p.jump) {
            step.before = gone;
            if (gone < 1.6f) { step.jump = true; step.to = PlaceOf(q); }
            return true;
        }
        if (gone >= ahead) return true;
        i = p.next;
    }
}

bool NavWalker::Step(signed char* x, signed char* y)
{
    PlayerView v = Player__Look();
    auto random = [this] { seed = seed * 1103515245u + 12345u; return seed >> 16 & 0x7FFF; };
    const int i = at++;
    const bool jumping = i - left < 120 && (i - left < 8 || !v.ground) && v.mode == AVATAR_MODE_ROAM;
    NavStep step;
    if (!jumping && Nav__Next(v.pos, ahead, step)) {
        landing = step.to;
        if (step.jump && v.ground) {
            float away = hypotf(landing.x - v.pos.x, landing.z - v.pos.z), up = landing.y - v.pos.y;
            left = i;
            second = 8 + random() % 26;
            glide = away > 5.0f && random() % 2;
            if (away < 4.0f && up < 1.5f && random() % 3) second = 1000;        // one jump is enough
        }
    }
    float dx = landing.x - v.pos.x, dz = landing.z - v.pos.z, away = hypotf(dx, dz);
    if (i % 16 == 15) {         // something is in the way that the map does not show, like a low step: over it
        if (!jumping && v.ground && away > 1.0f && hypotf(v.pos.x - before.x, v.pos.z - before.z) < 0.35f) { left = i; second = 10 + random() % 16; }
        before = v.pos;
    }
    Player__Stick(dx, dz, away < 0.4f ? 0.0f : away < 1.2f ? 0.7f : 1.0f, x, y);
    auto press = [&](int start) { return i >= start && i < start + 4; };
    if (press(left) || press(left + second) || (glide && i > left + second && !v.ground && i < left + 120)) return true;
    return v.mode == AVATAR_MODE_LEDGE && i % 30 >= 10 && i % 30 < 14;
}

void Nav__Write(const std::string& path, const Vec3f&)
{
    FILE* f = sMap ? fopen(path.c_str(), "w") : 0;
    if (!f) return;
    const Map& m = *sMap;
    for (int i = 0; i < m.points; i++) {
        const Point& p = m.point[i];
        Vec3f at = PlaceOf(p);
        fprintf(f, "%.1f %.1f %.2f %.2f %s%s\n", at.x, at.z, p.y, p.slope, p.wet ? "wet:" : "", p.surface == 0xFF || !gSurfaces ? "-" : gSurfaces->GetEntryName(p.surface));
    }
    if (sThere) for (int i = m.start; i >= 0; i = m.point[i].next) { Vec3f p = PlaceOf(m.point[i]); fprintf(f, "way %.1f %.2f %.1f %.1f\n", p.x, p.y, p.z, m.point[i].cost); }
    fclose(f);
}
