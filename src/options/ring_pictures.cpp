#include "ring_pictures.h"
#include <algorithm>
#include <math.h>
#include <thread>

namespace ring {
namespace {
constexpr int kFiner = 2;                               // so many dots of ours for a unit. The painting has about one
constexpr int kHeight = 480;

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

struct Point { float x, y; };
// The frame of the ring as it is painted, from where its two halves meet
const Point kFrameLeft[] = { { 324, 80 }, { 311.7f, 86 }, { 280, 84 }, { 255, 92.3f }, { 228.7f, 84.7f }, { 231.7f, 107.3f }, { 218.3f, 117.3f }, { 213.3f, 125 }, { 200, 127.3f }, { 190, 137.3f },
    { 179.3f, 150 }, { 175.3f, 160 }, { 167.7f, 168.3f }, { 165, 183.3f }, { 162.7f, 193.3f }, { 162.7f, 204.7f }, { 127.7f, 222.3f }, { 160, 237 }, { 162.7f, 246.7f }, { 165, 263.3f },
    { 169.3f, 276.7f }, { 176, 290 }, { 186, 302.7f }, { 190, 312 }, { 187.3f, 331.3f }, { 213.3f, 324.7f }, { 226.7f, 339.3f }, { 246.7f, 352.7f }, { 266.7f, 361 }, { 286.7f, 366 }, { 324, 373.3f } };
const Point kFrameRight[] = { { 320, 80 }, { 340, 80.7f }, { 353.3f, 84 }, { 373.3f, 86 }, { 395, 91.3f }, { 422, 83.3f }, { 420.7f, 104.7f }, { 424, 107 }, { 436.7f, 115.3f }, { 453.3f, 129 },
    { 466.7f, 145.3f }, { 480, 162 }, { 487.3f, 175 }, { 490.3f, 193.3f }, { 492, 208.7f }, { 500, 209.7f }, { 520.7f, 221.7f }, { 498.7f, 233 }, { 492, 235.7f }, { 491.3f, 247.3f },
    { 484.7f, 264 }, { 474.7f, 280.7f }, { 463.3f, 297.3f }, { 461.3f, 303.3f }, { 466.7f, 313.3f }, { 467, 331.7f }, { 443.3f, 324.7f }, { 433.3f, 327.7f }, { 413.3f, 340.7f }, { 386.7f, 351.3f },
    { 336.7f, 361.7f }, { 320, 361.7f } };
// The right side of the stones that stand at the edges of a wide picture
const Point kSideStones[] = { { 28, 60 }, { 28, 97 }, { 18, 107 }, { 8, 119 }, { 5, 126 }, { -2, 145 }, { -8, 170 }, { -24, 196 }, { -42, 208 }, { -42, 225 }, { -34, 235 }, { -14, 262 }, { -2, 285 },
    { 0, 292 }, { -1, 303 }, { -2, 316 }, { -4, 330 }, { -3, 345 }, { -3, 372 } };

struct Place { float left, top, end; };                 // of the first column of the console's picture; where the stone ends, also under the frame
const Place kPlaces[kRows] = { { -25, 38, 284 }, { -34, 189, 184 }, { -2.4f, 340, 306 } };
constexpr float kColumn = 1.2f;                         // units

float Smooth(float from, float to, float x)
{
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
float Light(const Dot& d) { return d.r * 0.3f + d.g * 0.59f + d.b * 0.11f; }
Dot operator*(const Dot& d, float k) { return { d.r * k, d.g * k, d.b * k, d.a * k }; }
Dot operator+(const Dot& a, const Dot& b) { return { a.r + b.r, a.g + b.g, a.b + b.b, a.a + b.a }; }
Dot Mix(const Dot& a, const Dot& b, float part) { return a * (1 - part) + b * part; }
Dot Darker(const Dot& d, float light) { return { d.r * light, d.g * light, d.b * light, d.a }; }
Dot Covered(const Dot& d) { return { d.r * d.a, d.g * d.a, d.b * d.a, d.a }; }        // the colour multiplied by the alpha, so that dots can be added

// ---- Sampling ----

// The four dots around a place between dots, and how much each counts (cubic, without overshooting much)
struct Taps { int first; float weights[4]; };
Taps TapsAt(float at)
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
Dot Limited(const Dot& d) { return { std::clamp(d.r, 0.0f, 1.0f), std::clamp(d.g, 0.0f, 1.0f), std::clamp(d.b, 0.0f, 1.0f), std::clamp(d.a, 0.0f, 1.0f) }; }

// The painting in our dots, 640 x 480 units, colours multiplied by the alpha
struct Painting {
    static constexpr int kWidth = kNarrowest * kFiner, kRowsOfDots = kHeight * kFiner;
    std::vector<Dot> dots;

    explicit Painting(const std::vector<Dot>& console) : dots(kWidth * kRowsOfDots)
    {
        std::vector<Taps> across(kWidth);
        for (int i = 0; i < kWidth; i++) across[i] = TapsAt((i + 0.5f) * kPaintingWidth / kWidth - 0.5f);
        std::vector<Dot> wide((size_t)kWidth * kPaintingHeight);
        ForEach(kPaintingHeight, [&](int y) {
            for (int i = 0; i < kWidth; i++) {
                Dot sum = {};
                for (int k = 0; k < 4; k++) sum = sum + Covered(console[y * kPaintingWidth + std::clamp(across[i].first + k, 0, kPaintingWidth - 1)]) * across[i].weights[k];
                wide[y * kWidth + i] = sum;
            }
        });
        ForEach(kRowsOfDots, [&](int j) {
            const Taps down = TapsAt((j + 0.5f) * kPaintingHeight / kRowsOfDots - 0.5f);
            const Dot* rows[4];
            for (int k = 0; k < 4; k++) rows[k] = &wide[std::clamp(down.first + k, 0, kPaintingHeight - 1) * kWidth];
            for (int i = 0; i < kWidth; i++) {
                Dot sum = {};
                for (int k = 0; k < 4; k++) sum = sum + rows[k][i] * down.weights[k];
                dots[j * kWidth + i] = Limited(sum);
            }
        });
    }
    const Dot& At(int i, int j) const { return dots[std::clamp(j, 0, kRowsOfDots - 1) * kWidth + std::clamp(i, 0, kWidth - 1)]; }
    Dot Between(float x, float y) const                 // units
    {
        const float across = std::clamp(x * kFiner - 0.5f, 0.0f, kWidth - 1.001f), down = std::clamp(y * kFiner - 0.5f, 0.0f, kRowsOfDots - 1.001f);
        const int i = (int)across, j = (int)down;
        return Mix(Mix(At(i, j), At(i + 1, j), across - i), Mix(At(i, j + 1), At(i + 1, j + 1), across - i), down - j);
    }
};

// ---- Shapes ----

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
Mask Inside(const Point* points, int count, const Part& part)
{
    constexpr int kFinerStill = 4;
    Mask mask(part);
    std::vector<float> crossings;
    for (int j = 0; j < part.height; j++) for (int k = 0; k < kFinerStill; k++) {
        const float y = (part.top + j + (k + 0.5f) / kFinerStill) / kFiner;
        crossings.clear();
        for (int i = 0; i < count; i++) {
            const Point &a = points[i], &b = points[(i + 1) % count];
            if ((a.y <= y) != (b.y <= y)) crossings.push_back((a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y)) * kFiner - part.left);
        }
        std::sort(crossings.begin(), crossings.end());
        float* row = mask.Row(part.top + j);
        for (size_t c = 0; c + 1 < crossings.size(); c += 2) {
            const float from = std::max(crossings[c], 0.0f), to = std::min(crossings[c + 1], (float)part.width);
            for (int i = (int)from; i < to; i++) row[i] += (std::min(to, i + 1.0f) - std::max(from, (float)i)) / kFinerStill;
        }
    }
    for (float& value : mask.values) value = std::min(value, 1.0f);
    return mask;
}

// size: standard deviation in units
Mask Blurred(const Mask& mask, float size)
{
    const float dots = size * kFiner;
    const int reach = (int)(dots * 3) + 1, width = mask.part.width, height = mask.part.height;
    std::vector<float> weights(reach + 1);
    float all = 0;
    for (int k = 0; k <= reach; k++) all += (weights[k] = expf(-(float)(k * k) / (2 * dots * dots))) * (k ? 2 : 1);
    for (float& w : weights) w /= all;
    Mask across(mask.part), result(mask.part);
    const int top = mask.part.top;
    ForEach(height, [&](int j) {
        std::vector<float> longer(width + 2 * reach);
        const float* from = mask.Row(top + j);
        std::fill_n(longer.begin(), reach, from[0]);
        std::copy_n(from, width, longer.begin() + reach);
        std::fill_n(longer.begin() + reach + width, reach, from[width - 1]);
        float* to = across.Row(top + j);
        const float* middle = &longer[reach];
        for (int i = 0; i < width; i++) to[i] = middle[i] * weights[0];
        for (int k = 1; k <= reach; k++) for (int i = 0; i < width; i++) to[i] += (middle[i - k] + middle[i + k]) * weights[k];
    });
    ForEach(height, [&](int j) {
        float* to = result.Row(top + j);
        const float* middle = across.Row(top + j);
        for (int i = 0; i < width; i++) to[i] = middle[i] * weights[0];
        for (int k = 1; k <= reach; k++) {
            const float *above = across.Row(top + std::max(j - k, 0)), *below = across.Row(top + std::min(j + k, height - 1));
            for (int i = 0; i < width; i++) to[i] += (above[i] + below[i]) * weights[k];
        }
    });
    return result;
}

// ---- The stones of the entries ----

using Stone = std::vector<Dot>;

// The purple stone is cut off straight at its lower side, because the console's wall goes on there. It gets the broken edge of the blue one.
Stone WithLowerEdge(const Stone& stone, const Stone& blue)
{
    constexpr int kEdge = 9;
    Stone result = stone;
    const float whole = std::max(1e-3f, blue[40 * kStoneWidth + 120].a);
    for (int x = 0; x < kStoneWidth; x++) {
        const int from = x < 172 ? 40 + abs(x % 200 - 100) : 60;
        const float above = stone[(kStoneHeight - kEdge - 1) * kStoneWidth + x].a;
        for (int k = 0; k < kEdge; k++) {
            const int y = kStoneHeight - kEdge + k;
            Dot& d = result[y * kStoneWidth + x];
            d = Darker(d, 1 - 0.65f * k / (kEdge - 1));
            d.a = std::min(d.a, above * std::clamp(blue[y * kStoneWidth + from].a / whole, 0.0f, 1.0f));
        }
    }
    return result;
}

// The console's stones fade to black towards the edge of the 4:3 screen. This one does not and is longer: a part of it is repeated to the left, every second time turned
// by half, so that the grain runs on in the same direction. Its columns go from `first`, a negative number, to those of the console's.
Stone Longer(const Stone& stone, int first)
{
    constexpr int kFrom = 62, kTo = 152, kLength = kTo - kFrom;
    Stone c = stone;
    for (Dot& d : c) d = { d.r * 0.87f, d.g * 0.87f, d.b * 0.87f, std::min(d.a / 0.72f, 1.0f) };
    float column[kStoneWidth] = {}, soft[kStoneWidth] = {}, inner[kStoneHeight];
    for (int x = 0; x < kStoneWidth; x++) for (int y = 10; y < 54; y++) column[x] += Light(c[y * kStoneWidth + x]) / 44;
    for (int x = 0; x < kStoneWidth; x++) for (int k = -10; k <= 10; k++) soft[x] += column[std::clamp(x + k, 0, kStoneWidth - 1)] / 21;
    float goal = 0;
    for (int x = 112; x < 150; x++) goal += soft[x] / 38;
    for (int y = 0; y < kStoneHeight; y++) inner[y] = Smooth(5, 11, (float)y) * (1 - Smooth(54, 60, (float)y));
    Dot tone = {};
    for (int y = 14; y < 50; y++) for (int x = 112; x < 150; x++) tone = tone + c[y * kStoneWidth + x] * (1.0f / (36 * 38));
    tone = tone * (1 / std::max(Light(tone), 1e-3f));
    for (int x = 0; x < kStoneWidth; x++) {
        const float gain = x < 150 ? 1 + (std::clamp(goal / std::max(soft[x], 0.02f), 1.0f, 5.0f) - 1) * (1 - Smooth(118, 150, (float)x)) : 1;
        for (int y = 0; y < kStoneHeight; y++) {
            const float part = (1 - Smooth(112, 146, (float)x)) * inner[y];
            if (part <= 0) continue;
            Dot& d = c[y * kStoneWidth + x];
            const float light = goal * expf(std::clamp(logf(std::max(Light(d) * gain, 0.004f) / goal), -1.6f, 1.0f) * 0.62f);
            const float alpha = d.a;
            d = Limited(Mix(d, tone * light, part));
            d.a = alpha;
        }
    }
    const int width = kStoneWidth - first, last = std::max(0, (kFrom - first + kLength - 1) / kLength);
    Stone result((size_t)width * kStoneHeight);
    std::vector<float> weights(width);
    for (int k = 0; k <= last; k++) {
        const float from = (float)(kFrom - kLength * k), to = from + kLength;
        for (int i = 0; i < width; i++) {
            const int x = first + i;
            const float w = (k == last ? 1 : Smooth(from - 9, from + 9, (float)x)) * (k == 0 ? 1 : 1 - Smooth(to - 9, to + 9, (float)x));
            if (w <= 0) continue;
            weights[i] += w;
            const int source = std::clamp(x + kLength * k, 45, kStoneWidth - 1), turned = std::clamp(kFrom + kTo - (x + kLength * k), 45, 175);
            for (int y = 0; y < kStoneHeight; y++) {
                Dot d = c[y * kStoneWidth + source];
                if (k & 1) {
                    const float alpha = d.a;
                    d = Mix(d, c[(kStoneHeight - 1 - y) * kStoneWidth + turned], inner[y]);
                    d.a = alpha;
                }
                result[y * width + i] = result[y * width + i] + d * w;
            }
        }
    }
    for (int y = 0; y < kStoneHeight; y++) for (int i = 0; i < width; i++) result[y * width + i] = result[y * width + i] * (1 / weights[i]);
    return result;
}

// Gives a long stone the colours of the console's red one, by their brightness.
Stone Recoloured(const Stone& stone, const Stone& red, int first)
{
    constexpr int kSteps = 24;
    const int width = kStoneWidth - first;
    float mean = 0, spread = 0, redMean = 0, redSpread = 0;
    int count = 0;
    for (int y = 8; y < 56; y++) for (int x = 100; x < 160; x++, count++) {
        const float l = Light(stone[y * width + x - first]);
        mean += l;
        spread += l * l;
    }
    mean /= count;
    spread = sqrtf(std::max(spread / count - mean * mean, 0.0f));
    std::vector<Dot> colours;
    for (int y = 14; y < 44; y++) for (int x = 30; x < 200; x++) colours.push_back(red[y * kStoneWidth + x]);
    std::sort(colours.begin(), colours.end(), [](const Dot& a, const Dot& b) { return Light(a) < Light(b); });
    for (const Dot& d : colours) { redMean += Light(d); redSpread += Light(d) * Light(d); }
    redMean /= colours.size();
    redSpread = sqrtf(std::max(redSpread / colours.size() - redMean * redMean, 0.0f));
    float lights[kSteps + 2] = {};
    Dot steps[kSteps + 2] = {};
    for (int i = 0; i < kSteps; i++) {
        const size_t from = colours.size() * i / kSteps, to = colours.size() * (i + 1) / kSteps;
        for (size_t k = from; k < to; k++) steps[i + 1] = steps[i + 1] + colours[k] * (1.0f / (to - from));
        lights[i + 1] = Light(steps[i + 1]);
    }
    lights[kSteps + 1] = 1;
    steps[kSteps + 1] = Limited(steps[kSteps] * 1.25f);
    const float stretch = std::min(redSpread / std::max(spread, 1e-3f), 1.1f);
    Stone result = stone;
    for (Dot& d : result) {
        const float light = std::clamp((Light(d) - mean) * stretch + redMean, 0.0f, 1.0f), alpha = d.a;
        int i = 0;
        while (i < kSteps && light > lights[i + 1]) i++;
        d = Darker(Mix(steps[i], steps[i + 1], (light - lights[i]) / std::max(lights[i + 1] - lights[i], 1e-6f)), 0.87f);
        d.a = alpha;
    }
    return result;
}

// ---- Pictures ----

struct Canvas {
    Area area;
    int width, height;
    std::vector<Dot> dots;

    explicit Canvas(const Area& area) : area(area), width((int)area.width * kFiner), height((int)area.height * kFiner), dots((size_t)width * height) {}
    float X(int i) const { return area.left + (i + 0.5f) / kFiner; }
    float Y(int j) const { return area.top + (j + 0.5f) / kFiner; }
};

Dot Uncovered(const Dot& d) { return d.a > 0.004f ? Dot { std::min(d.r / d.a, 1.0f), std::min(d.g / d.a, 1.0f), std::min(d.b / d.a, 1.0f), d.a } : Dot { 0, 0, 0, d.a }; }

// Each level has the mean of four dots of the one before. In the end the colours are not multiplied by the alpha any more.
Picture Finish(const Canvas& canvas)
{
    constexpr int kLevels = 3;                              // a small window has a third of our dots
    Picture picture = { canvas.area, canvas.width, canvas.height, kLevels, {} };
    size_t bytes = 0;
    for (int l = 0; l < kLevels; l++) bytes += (size_t)(canvas.width >> l) * (canvas.height >> l) * 4;
    picture.dots.resize(bytes);
    unsigned char* to = picture.dots.data();
    std::vector<Dot> smaller;
    const std::vector<Dot>* level = &canvas.dots;
    int width = canvas.width, height = canvas.height;
    for (int l = 0;; l++) {
        for (const Dot& covered : *level) {
            const Dot d = Uncovered(covered);
            *to++ = (unsigned char)(d.r * 255 + 0.5f);
            *to++ = (unsigned char)(d.g * 255 + 0.5f);
            *to++ = (unsigned char)(d.b * 255 + 0.5f);
            *to++ = (unsigned char)(d.a * 255 + 0.5f);
        }
        if (l == kLevels - 1) return picture;
        std::vector<Dot> next((size_t)(width / 2) * (height / 2));
        for (int y = 0; y < height / 2; y++) for (int x = 0; x < width / 2; x++) {
            const Dot* d = &(*level)[(size_t)(2 * y) * width + 2 * x];
            next[(size_t)y * (width / 2) + x] = (d[0] + d[1] + d[width] + d[width + 1]) * 0.25f;
        }
        smaller = std::move(next);
        level = &smaller;
        width /= 2;
        height /= 2;
    }
}

constexpr float kGroove = 8;                            // as far as the dark groove around a stone goes. It belongs to the stone, so it fades in and out with it

// The stone of a row, on the left side of a picture that is `beside` units wider there than the 4:3 screen: as far as to its edge, and darker towards it
Canvas PlaceStone(const Stone& stone, int first, Row row, bool isLit, float beside)
{
    const Place& place = kPlaces[row];
    const float left = -beside - kGroove, top = floorf(place.top) - kGroove;
    Canvas canvas({ left, top, 2 * ceilf((place.end - left) / 2) + kGroove, kStoneHeight + 2 * kGroove });
    const int width = kStoneWidth - first;
    std::vector<Taps> across(canvas.width);
    for (int i = 0; i < canvas.width; i++) across[i] = TapsAt((canvas.X(i) - place.left) / kColumn - first - 0.5f);
    for (int j = 0; j < canvas.height; j++) {
        const Taps down = TapsAt(canvas.Y(j) - place.top - 0.5f);
        for (int i = 0; i < canvas.width; i++) {
            Dot sum = {};
            for (int k = 0; k < 4; k++) {
                const int y = down.first + k;
                if (y < 0 || y >= kStoneHeight) continue;
                for (int l = 0; l < 4; l++) {
                    const int x = std::max(across[i].first + l, 0);
                    if (x < width) sum = sum + Covered(stone[(size_t)y * width + x]) * (down.weights[k] * across[i].weights[l]);
                }
            }
            const float x = canvas.X(i), end = row == kMiddle ? 1 - Smooth(place.end - 4, place.end, x) : 1;       // a hard end would show in the hole of the ring
            const float light = Smooth(-beside - 12, 135 - beside * 0.55f, x);
            canvas.dots[(size_t)j * canvas.width + i] = Darker(Limited(sum), isLit ? 0.5f + 0.5f * light : 0.22f + 0.78f * light) * end;
        }
    }
    return canvas;
}

// How dark a joint between two stones is, so far away from its middle. down: where on its way, because it is no straight line.
float Joint(float away, float down)
{
    const float d = away - 1.5f * sinf(down / 7.0f) - 0.8f * sinf(down / 2.9f + 1);
    if (d < -20 || d > 20) return 0;
    return std::clamp(expf(-(d * d) / 4) * 0.92f + expf(-(d * d) / 36) * 0.45f, 0.0f, 0.96f);
}

// The console's painting, cut anew. x and y: the dot, counted from the upper left corner of the 4:3 screen
class Wall {
public:
    Wall(const Painting& painting, const Canvas& canvas) : painting_(painting), canvas_(canvas), first_((int)canvas.area.left * kFiner), side_(SideMask(first_)), dark_(Blurred(side_, 3.2f)) {}

    Dot At(int i, int j, float frameRight, float frameShadow) const
    {
        const float right = canvas_.X(i), down = canvas_.Y(j);
        const Dot d = Cut(i, j, frameRight, frameShadow);
        // Where stones end that belong together no more, there is a joint. One sees it while the entries are away.
        const float joint = std::max(Joint(down - 70, right), Joint(down - 372, right));
        if (joint <= 0) return d;
        return Darker(d, 1 - joint * (right < kAxis ? side_.At(first_ + i, j) : Smooth(403, 420, right)));
    }

private:
    static_assert(kFiner == 2);
    const Painting& painting_;
    const Canvas& canvas_;
    const int first_;
    const Mask side_, dark_;

    Dot Cut(int i, int j, float frameRight, float frameShadow) const
    {
        const int x = first_ + i;
        const float right = canvas_.X(i), down = canvas_.Y(j);
        const float band = Smooth(68, 72, down) * (1 - Smooth(370, 374, down));     // between the upper and the lower stones, whose places hide its ends
        if (right < kAxis) return band < 1 ? Mix(Console(x, j, right, down), Side(x, j, right, down), band) : Side(x, j, right, down);
        const float keeps = std::max({ frameRight, 1 - Smooth(403, 407, right), 1 - band });
        const Dot own = keeps > 0 ? Console(x, j, right, down) : Dot {};
        if (keeps >= 1) return own;
        // The left side in the mirror. Around the ring it is a little closer to it, so that its own frame lies under the real one.
        const float mirrored = 2 * kAxis - right, middle = 221, closer = 1.03f, part = Smooth(40, 90, mirrored);
        Dot d = part > 0 ? painting_.Between(std::clamp(kAxis + (mirrored - kAxis) * closer, 0.0f, 639.0f), middle + (down - middle) * closer) : Dot {};
        if (part < 1) d = Mix(Side((int)(4 * kAxis) - 1 - x, j, mirrored, down), d, part);
        return Mix(Darker(d, 1 - 0.45f * frameShadow), own, keeps);
    }

    static Mask SideMask(int first)
    {
        const float beyond = (float)first / kFiner - 40;
        std::vector<Point> points = { { beyond, 372 }, { beyond, 60 } };
        points.insert(points.end(), std::begin(kSideStones), std::end(kSideStones));
        const int end = 44 * kFiner, top = 46 * kFiner;     // as far as its shadow goes
        return Blurred(Inside(points.data(), (int)points.size(), { first, top, end - first, 386 * kFiner - top }), 0.7f);
    }

    // Where nothing had to be cut: beside the 4:3 screen its mirror image, and below the painting once more, with a joint between
    Dot Console(int x, int j, float right, float down) const
    {
        constexpr int kWidth = Painting::kWidth;
        const float low = Smooth(368, 372, down);
        Dot d = low < 1 ? painting_.At(x < 0 ? -1 - x : x >= kWidth ? 2 * kWidth - 1 - x : x, j) : Dot {};
        if (low > 0) {
            const float joint = std::max(Joint(right, down), Joint(right - kNarrowest, down)) * low;
            d = Darker(Mix(d, painting_.At(x < 0 ? x + kWidth : x >= kWidth ? x - kWidth : x, j), low), 1 - joint);
        }
        return d;
    }

    // The left side: the painting, and at the edge whole stones with spirals, which are those of its right edge in the mirror
    Dot Side(int x, int j, float right, float down) const
    {
        const float part = side_.At(x, j), dark = dark_.At(x, j);
        Dot d = {};
        if (part < 1) {
            d = Darker(painting_.At(x < 0 ? -1 - x : x, j), 1 - 0.75f * dark);
            d.a = std::max(d.a, dark * 0.9f);
        }
        if (part <= 0) return d;
        // from column 330 to the edge at 640, and in a very wide picture back again behind a joint
        constexpr int kFirst = 330 * kFiner, kWay = 310 * kFiner;
        int at = std::max(526 * kFiner - 1 - x - kFirst, 0);
        const int way = at / kWay;
        at %= kWay;
        const float edge = 526 - kNarrowest;
        const float joint = Joint(right - edge, down), cut = expf(-(right + 2) * (right + 2) / 20.25f) * Smooth(286, 300, down);
        const Dot stones = Darker(painting_.At(kFirst + (way & 1 ? kWay - 1 - at : at), j + 68 * kFiner), (1 - 0.8f * cut) * (1 - joint));
        return Mix(d, stones, part);
    }
};

bool IsInside(const Point* points, int count, float x, float y)
{
    bool inside = false;
    for (int i = 0; i < count; i++) {
        const Point &a = points[i], &b = points[(i + 1) % count];
        if ((a.y <= y) != (b.y <= y) && x < a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y)) inside = !inside;
    }
    return inside;
}
}

Pictures Make(const Console& console, int width)
{
    const float beside = (width - kNarrowest) * 0.5f;
    const Stone purple[2] = { WithLowerEdge(console.purple[0], console.blue[0]), WithLowerEdge(console.purple[1], console.blue[0]) };
    const int column = std::min(0, (int)floorf((-beside - kPlaces[kLower].left) / kColumn) - 4);
    std::vector<Canvas> stones[kRows];
    for (std::vector<Canvas>& both : stones) both.assign(2, Canvas({}));
    ForEach(2 * kRows, [&](int i) {
        const Row row = Row(i / 2);
        const int lit = i % 2;
        Stone stone = Longer(row == kUpper ? console.blue[lit] : purple[lit], column);
        if (row == kLower) stone = Recoloured(stone, console.red[lit], column);
        stones[row][lit] = PlaceStone(stone, column, row, lit, beside);
    });

    const Painting painting(console.painting);
    Canvas wall({ -beside, 0, (float)width, kHeight });
    const int first = (int)wall.area.left * kFiner;
    // Where a stone will lie, on both sides
    Mask places({ first, 28 * kFiner, wall.width, 384 * kFiner });
    const int mirror = (int)(2 * kAxis) * kFiner - 1;
    for (const std::vector<Canvas>& both : stones) {
        const Canvas& stone = both[0];
        const int left = (int)stone.area.left * kFiner, top = (int)stone.area.top * kFiner;
        for (int j = 0; j < stone.height; j++) for (int i = 0; i < stone.width; i++) {
            const float part = stone.dots[(size_t)j * stone.width + i].a;
            float* row = places.Row(top + j);
            for (const int x : { left + i - first, mirror - left - i - first }) if (x >= 0 && x < wall.width) row[x] = std::max(row[x], part);
        }
    }
    const Mask groove = Blurred(places, 2.4f);
    for (std::vector<Canvas>& both : stones) for (Canvas& stone : both) {
        const int left = (int)stone.area.left * kFiner, top = (int)stone.area.top * kFiner;
        for (int j = 0; j < stone.height; j++) for (int i = 0; i < stone.width; i++) {
            Dot& d = stone.dots[(size_t)j * stone.width + i];
            d.a += (1 - d.a) * groove.At(std::max(left + i, first), top + j) * 0.8f;
        }
    }

    Canvas frame({ 104, 64, 440, 336 });                // with its shadow
    const Part around = { (int)frame.area.left * kFiner, (int)frame.area.top * kFiner, frame.width, frame.height };
    Mask ring = Blurred(Inside(kFrameLeft, std::size(kFrameLeft), around), 0.5f), lower(around);
    const Mask right = Blurred(Inside(kFrameRight, std::size(kFrameRight), around), 0.5f), rightShadow = Blurred(right, 3);
    for (size_t i = 0; i < ring.values.size(); i++) ring.values[i] = std::max(ring.values[i], right.values[i]);
    const int falls = (int)(2.5f * kFiner) * around.width;
    std::copy(ring.values.begin(), ring.values.end() - falls, lower.values.begin() + falls);
    const Mask shadow = Blurred(ring, 2.2f), shadowBelow = Blurred(lower, 3);

    const Wall cut(painting, wall);
    ForEach(wall.height, [&](int j) {
        for (int i = 0; i < wall.width; i++) wall.dots[(size_t)j * wall.width + i] = cut.At(i, j, right.At(first + i, j), rightShadow.At(first + i, j));
    });
    // The frame once more, over the stones, and its shadow on them
    for (int j = 0; j < frame.height; j++) for (int i = 0; i < frame.width; i++) {
        const int x = around.left + i, y = around.top + j;
        const float part = ring.At(x, y) * Smooth(0.002f, 0.06f, groove.At(x, y));
        const float dark = 0.72f * std::min(std::max(shadow.At(x, y), shadowBelow.At(x, y)), 1.0f) * places.At(x, y);
        Dot d = Uncovered(wall.dots[(size_t)y * wall.width + x - first]) * part;
        d.a = part + (1 - part) * dark;
        frame.dots[(size_t)j * frame.width + i] = d;
    }

    Pictures made = { width, {}, {}, {} };
    ForEach(4, [&](int i) {             // the wall is as much as all others together
        if (i == 0) made.wall = Finish(wall);
        else for (int lit = 0; lit < 2; lit++) made.stones[i - 1][lit] = Finish(stones[i - 1][lit]);
    });
    made.frame = Finish(frame);
    return made;
}

float EndOfStone(Row row)
{
    static const float kEnds[kRows] = { 257, 162, 257 };
    return kEnds[row];
}

bool IsAtStone(Row row, bool right, float x, float y)
{
    // What the pictures of the stones have around them, and their broken ends at the ring
    static const struct { float top, bottom, endsAtTop, endsAtBottom, whole; } kSeen[kRows] = { { 41, 97, 257, 213, 66 }, { 190, 249, 184, 184, 249 }, { 342, 399, 204, 257, 382 } };
    const auto& seen = kSeen[row];
    if (y < seen.top || y > seen.bottom) return false;
    if (IsInside(kFrameLeft, std::size(kFrameLeft), x, y) || IsInside(kFrameRight, std::size(kFrameRight), x, y)) return false;
    if (right) x = 2 * kAxis - x;
    const float part = row == kUpper ? std::clamp((y - seen.whole) / (seen.bottom - 6 - seen.whole), 0.0f, 1.0f) : std::clamp((y - seen.top) / (seen.whole - seen.top), 0.0f, 1.0f);
    return x <= seen.endsAtTop + (seen.endsAtBottom - seen.endsAtTop) * part;
}
}
