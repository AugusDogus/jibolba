#include "nav.h"
#include "game/functions.h"
#include "game/avatar.h"
#include "game/query.h"
#include "game/surface_types.h"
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
const float kFar = 1e6f, kStep = 1.1f, kJumpUp = 4.6f, kJumpFar = 8.5f;
struct Point { float y, slope, cost; int next; short x, z; unsigned char surface; };
struct Map {
    float x0, z0, cell;
    int w, h, points, start;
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
            m.point[m.points++] = { hit.pos.y, hit.normal.y, kFar, -1, (short)x, (short)z, hit.surface };
            from.y = hit.pos.y - 0.3f;
            if (from.y <= bottom) break;
        }
    }
    m.first[m.w * m.h] = m.points;
}

void FindWays(const Vec3f& from, const Vec3f& to, float radius)
{
    Map& m = *sMap;
    Ray ray;
    typedef std::pair<float, std::pair<int, int>> Entry;     // length, place, the next one on the way
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    std::vector<float> promised(m.points, kFar);
    for (int i = 0; i < m.points; i++) {
        Vec3f p = PlaceOf(m.point[i]);
        if (hypotf(p.x - to.x, p.z - to.z) <= radius + m.cell && fabsf(p.y - to.y) < 4.0f && m.point[i].slope > 0.5f) { open.push({ 0.0f, { i, -1 } }); promised[i] = 0.0f; }
    }
    // Where he is now: the ground right under him.
    m.start = -1;
    float best = 4.0f;
    for (int i = 0; i < m.points; i++) {
        Vec3f p = PlaceOf(m.point[i]);
        float away = hypotf(p.x - from.x, p.z - from.z) + fabsf(p.y - from.y) * 0.5f;
        if (away < best && m.point[i].slope > 0.5f) { best = away; m.start = i; }
    }
    const int reach = (int)(kJumpFar / m.cell);
    float enough = kFar;
    while (!open.empty()) {
        Entry e = open.top();
        open.pop();
        int n = e.second.first, next = e.second.second;
        Point& p = m.point[n];
        if (p.cost < kFar) continue;
        if (e.first > enough) break;
        if (next >= 0) {
            const Point& q = m.point[next];
            Vec3f a = PlaceOf(p, 1.2f), b = PlaceOf(q, 1.2f);
            bool walk = abs(p.x - q.x) <= 1 && abs(p.z - q.z) <= 1 && fabsf(p.y - q.y) <= kStep;
            bool free;
            if (walk) free = ray.Free(a, b);
            else {
                float top = (p.y > q.y ? p.y : q.y) + 2.2f;
                Vec3f up(a.x + (b.x - a.x) * 0.3f, top, a.z + (b.z - a.z) * 0.3f);
                free = ray.Free(a, up) && ray.Free(up, b);
            }
            if (!free) { if (promised[n] >= e.first) promised[n] = kFar; continue; }
        }
        p.cost = e.first;
        p.next = next;
        if (n == m.start) enough = p.cost * 1.5f + 60.0f;
        for (int dz = -reach; dz <= reach; dz++) for (int dx = -reach; dx <= reach; dx++) {
            int x = p.x + dx, z = p.z + dz;
            if (x < 0 || z < 0 || x >= m.w || z >= m.h) continue;
            float d = sqrtf((float)(dx * dx + dz * dz)) * m.cell;
            if (d > kJumpFar) continue;
            for (int i = m.first[z * m.w + x]; i < m.first[z * m.w + x + 1]; i++) {
                Point& o = m.point[i];
                if (o.cost < kFar || o.slope < 0.5f || i == n) continue;
                float up = p.y - o.y, cost;
                if (abs(dx) <= 1 && abs(dz) <= 1 && fabsf(up) <= kStep) cost = d + fabsf(up);
                else if (up <= kJumpUp && up > -40.0f && d <= kJumpFar - (up > 0 ? up * 0.7f : 0.0f)) cost = d * d * 0.6f + 6.0f + (up > 0 ? up * 3.0f : 0.0f);
                else continue;
                cost += p.cost;
                if (cost < promised[i]) { promised[i] = cost; open.push({ cost, { i, n } }); }
            }
        }
    }
}
}

bool Nav__There() { return sThere; }
void Nav__Forget() { sThere = false; }

bool Nav__Make(const Vec3f& from, const Vec3f& to, float radius, float margin)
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
    fflush(0);
    void (*before)(int) = signal(SIGCHLD, SIG_DFL);
    pid_t pid = fork();
    if (!pid) {
        FindGround(std::max(from.y, to.y) + 35.0f, std::min(from.y, to.y) - 40.0f);
        FindWays(from, to, radius);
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
bool IsWalk(const Point& a, const Point& b) { return abs(a.x - b.x) <= 1 && abs(a.z - b.z) <= 1 && fabsf(a.y - b.y) <= kStep; }
}

float Nav__Away(const Vec3f& at) { float best; return PlaceNear(at, best) >= 0 ? best : 5000.0f; }

bool Nav__Ground(float atX, float y, float atZ)
{
    if (!sMap || !sMap->points) return true;
    const Map& m = *sMap;
    int x = (int)lrintf((atX - m.x0) / m.cell), z = (int)lrintf((atZ - m.z0) / m.cell);
    if (x < 0 || z < 0 || x >= m.w || z >= m.h) return true;
    for (int i = m.first[z * m.w + x]; i < m.first[z * m.w + x + 1]; i++) if (m.point[i].y < y + 2.0f && m.point[i].y > y - 5.0f && m.point[i].slope > 0.5f) return true;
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
        if (p.next < 0) return true;
        const Point& q = m.point[p.next];
        if (!IsWalk(p, q)) {
            step.before = gone;
            if (gone < 1.6f) { step.jump = true; step.to = PlaceOf(q); }
            return true;
        }
        if (gone >= ahead) return true;
        i = p.next;
    }
}

void Nav__Write(const std::string& path, const Vec3f&)
{
    FILE* f = sMap ? fopen(path.c_str(), "w") : 0;
    if (!f) return;
    const Map& m = *sMap;
    for (int i = 0; i < m.points; i++) {
        const Point& p = m.point[i];
        Vec3f at = PlaceOf(p);
        fprintf(f, "%.1f %.1f %.2f %.2f %s\n", at.x, at.z, p.y, p.slope, p.surface == 0xFF || !gSurfaces ? "-" : gSurfaces->GetEntryName(p.surface));
    }
    if (sThere) for (int i = m.start; i >= 0; i = m.point[i].next) { Vec3f p = PlaceOf(m.point[i]); fprintf(f, "way %.1f %.2f %.1f %.1f\n", p.x, p.y, p.z, m.point[i].cost); }
    fclose(f);
}
