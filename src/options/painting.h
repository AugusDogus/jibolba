#pragma once
// Tools to make pictures of the menus out of the console's while the program runs: dots, places between dots, shapes. Only
// numbers go in and out, so this can work on any thread.
#include <algorithm>
#include <math.h>
#include <thread>
#include <vector>

namespace painting {
constexpr int kFiner = 2;                               // so many dots of ours for a unit. The painting has about one
struct Dot { float r, g, b, a; };                       // the colour is not multiplied by the alpha
struct Point { float x, y; };
struct Area { float left, top, width, height; };

struct Picture {
    Area area;
    int width, height, levels;                          // the levels stand one behind the other, each half as wide and high
    std::vector<unsigned char> dots;                    // RGBA
};

// Does something for each number below count, on a few threads: the menu must not wait for this on a slow computer either.
template <class F> void ForEach(int count, const F& function)
{
    const int threads = std::clamp((int)std::thread::hardware_concurrency(), 1, 4);
    const auto part = [&](int t) { for (int i = count * t / threads; i < count * (t + 1) / threads; i++) function(i); };
    std::vector<std::thread> others;
    for (int t = 1; t < threads; t++) others.emplace_back(part, t);
    part(0);
    for (std::thread& t : others) t.join();
}

inline float Smooth(float from, float to, float x)
{
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
inline float Light(const Dot& d) { return d.r * 0.3f + d.g * 0.59f + d.b * 0.11f; }
inline Dot operator*(const Dot& d, float k) { return { d.r * k, d.g * k, d.b * k, d.a * k }; }
inline Dot operator+(const Dot& a, const Dot& b) { return { a.r + b.r, a.g + b.g, a.b + b.b, a.a + b.a }; }
inline Dot Mix(const Dot& a, const Dot& b, float part) { return a * (1 - part) + b * part; }
inline Dot Darker(const Dot& d, float light) { return { d.r * light, d.g * light, d.b * light, d.a }; }
inline Dot Covered(const Dot& d) { return { d.r * d.a, d.g * d.a, d.b * d.a, d.a }; }        // the colour multiplied by the alpha, so that dots can be added

// The four dots around a place between dots, and how much each counts (cubic, without overshooting much)
struct Taps { int first; float weights[4]; };
inline Taps TapsAt(float at)
{
    Taps t;
    const float whole = floorf(at), x = at - whole;
    t.first = (int)whole - 1;
    t.weights[0] = ((-0.5f * x + 1) * x - 0.5f) * x;
    t.weights[1] = (1.5f * x - 2.5f) * x * x + 1;
    t.weights[2] = ((-1.5f * x + 2) * x + 0.5f) * x;
    t.weights[3] = (0.5f * x - 0.5f) * x * x;
    return t;
}
inline Dot Limited(const Dot& d) { return { std::clamp(d.r, 0.0f, 1.0f), std::clamp(d.g, 0.0f, 1.0f), std::clamp(d.b, 0.0f, 1.0f), std::clamp(d.a, 0.0f, 1.0f) }; }

// How much of each dot belongs to something, 0 to 1, in a part of the picture; nothing does outside. Dots are counted from the upper left corner of the 4:3 screen.
struct Part { int left, top, width, height; };
struct Mask {
    Part part;
    std::vector<float> values;

    explicit Mask(const Part& part) : part(part), values((size_t)part.width * part.height) {}
    float* Row(int y) { return &values[(size_t)(y - part.top) * part.width]; }          // from part.left on
    const float* Row(int y) const { return &values[(size_t)(y - part.top) * part.width]; }
    float At(int x, int y) const
    {
        const int i = x - part.left, j = y - part.top;
        return i < 0 || j < 0 || i >= part.width || j >= part.height ? 0 : values[(size_t)j * part.width + i];
    }
};
// The inside of a line around something
Mask Inside(const Point* points, int count, const Part& part);
bool IsInside(const Point* points, int count, float x, float y);
Mask Blurred(const Mask& mask, float size);     // size: standard deviation in units

struct Canvas {
    Area area;
    int width, height;
    std::vector<Dot> dots;

    explicit Canvas(const Area& area) : area(area), width((int)area.width * kFiner), height((int)area.height * kFiner), dots((size_t)width * height) {}
    float X(int i) const { return area.left + (i + 0.5f) / kFiner; }
    float Y(int j) const { return area.top + (j + 0.5f) / kFiner; }
};
inline Dot Uncovered(const Dot& d) { return d.a > 0.004f ? Dot { std::min(d.r / d.a, 1.0f), std::min(d.g / d.a, 1.0f), std::min(d.b / d.a, 1.0f), d.a } : Dot { 0, 0, 0, d.a }; }
Picture Finish(const Canvas& canvas);           // of colours that are multiplied by the alpha
}
