#pragma once
// Rigid strips checked by DisplayLists in chunk_converter.cpp. Their arrays
// are native, while the indices in the display list remain big endian.
#include "game/model.h"
#include <cmath>
#include <cstdint>
#include <cstring>

namespace gx_geometry {
struct Point { float x, y, z; };
inline Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Point operator*(Point a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline Point Cross(Point a, Point b) { return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x}; }
inline float Dot(Point a, Point b) { return a.x*b.x + a.y*b.y + a.z*b.z; }

inline Point Transform(Point p, const float* m)
{
    return {m[0]*p.x + m[4]*p.y + m[8]*p.z + m[12],
            m[1]*p.x + m[5]*p.y + m[9]*p.z + m[13],
            m[2]*p.x + m[6]*p.y + m[10]*p.z + m[14]};
}

inline unsigned Index(const U8* v, int kind) { return kind == 2 ? v[0] : v[0] * 256 + v[1]; }

inline Point Position(const Model& m, const U8* v, int kind, const float* world)
{
    const unsigned i = Index(v, kind);
    Point p;
    memcpy(&p, (const U8*)m.positions + i * sizeof(Point), sizeof p);
    return Transform(p, world);
}

// Indexed attributes are still big endian in a display list. The arrays
// themselves are native. The first colour set holds the baked skylight.
struct Corner { Point p; float light, coverage; };
inline Corner Read(const Model& m, const ModelBatch& b, const uint8_t* v, const float* world)
{
    const int pos = b.hostFormat & 3, normal = b.hostFormat >> 2 & 3, color = b.hostFormat >> 4 & 3;
    Corner c{Position(m, v, pos, world), 1, 1};
    if (!color) return c;
    const uint8_t* rgb = v + pos - 1 + (normal ? normal - 1 : 0);
    if (color != 1) {
        if (!m.colorSetCount || !m.colorSets[0]) return c;
        const unsigned index = Index(rgb, color);
        rgb = (const uint8_t*)m.colorSets[0] + index * (m.flags & kModelColors32 ? 4 : 2);
    }
    if (m.flags & kModelColors32) {
        c.light = (rgb[0] + 2*rgb[1] + rgb[2]) / 1020.f;
        c.coverage = rgb[3] / 255.f;
    }
    else {
        uint16_t word;
        memcpy(&word, rgb, 2);
        if (color == 1) word = Index(rgb, 3);
        c.light = ((word >> 11) + ((word >> 5) & 63) + (word & 31)) / 125.f;
    }
    return c;
}
}
