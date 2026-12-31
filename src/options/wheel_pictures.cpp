#include "wheel_pictures.h"

namespace wheel {
using namespace painting;
namespace {
constexpr float kScale = 1.08f;                         // of the console's painting, and so much is a dot of it:
constexpr float kAcross = 640.0f / kPaintingSize * kScale, kDown = 480.0f / kPaintingSize * kScale;
constexpr Point kEye = { 258, 236.5f };                 // the middle of the wheel in the painting
constexpr float kStoneSize = 49;                        // height of an entry

// Along the cracks of the painting, in its dots: the wheel, and the frame of its eye. The wheel is the left half in the mirror.
const Point kWheel[] = { { 300, -8 }, { 228, -8 }, { 222, 9 }, { 202, 18 }, { 180, 28 }, { 162, 36 }, { 153, 47 }, { 136, 58 }, { 127, 68 }, { 113, 80 }, { 101, 92 }, { 94, 108 }, { 92, 124 },
    { 86, 142 }, { 80, 158 }, { 72, 170 }, { 67, 190 }, { 60, 200 }, { 56, 222 }, { 50, 238 }, { 50, 262 }, { 51, 291 }, { 55, 299 }, { 57, 318 }, { 63, 330 }, { 64, 346 }, { 74, 356 },
    { 79, 378 }, { 82, 392 }, { 98, 398 }, { 108, 412 }, { 112, 420 }, { 122, 432 }, { 127, 436 }, { 142, 452 }, { 155, 462 }, { 166, 468 }, { 180, 484 }, { 192, 500 }, { 200, 520 }, { 300, 520 } };
const Point kFrame[] = { { 300, 90 }, { 274, 92 }, { 269, 82 }, { 258, 78 }, { 250, 84 }, { 248, 91 }, { 226, 91 }, { 204, 99 }, { 183, 91 }, { 185, 113 }, { 178, 121 }, { 170, 126 }, { 168, 132 },
    { 158, 137 }, { 149, 149 }, { 144, 160 }, { 138, 172 }, { 134, 184 }, { 132, 198 }, { 130, 214 }, { 124, 222 }, { 101, 236 }, { 124, 249 }, { 130, 258 }, { 130, 270 }, { 134, 286 },
    { 141, 296 }, { 146, 310 }, { 155, 324 }, { 151, 331 }, { 152, 353 }, { 168, 344 }, { 178, 350 }, { 190, 363 }, { 204, 371 }, { 222, 378 }, { 246, 383 }, { 260, 397 }, { 274, 384 }, { 300, 383 } };
constexpr int kColumns = 300;                           // of the painting, as far as these lines go

// The three stones of the console have a shape each, and what is stone in their pictures. No two neighbours in the list have the same shape and colour.
enum Colour { kBlue, kPurple, kRed };
struct Stone { float left, right, top, bottom; };
const Stone kStone[3] = { { 19, 236, 1, 61 }, { 38, 217, 1, 60 }, { 21, 220, 10, 50 } };
const struct { Colour shape, colour; } kLook[kEntries] = { { kRed, kBlue }, { kBlue, kBlue }, { kPurple, kPurple }, { kRed, kPurple }, { kBlue, kRed }, { kPurple, kRed } };

// 0 for a picture of 4:3, 1 for one of 16:9 and wider ones
float Wide(int width) { return std::clamp((width - 640) / 213.0f, 0.0f, 1.0f); }
float RowAt(int entry) { return (entry - (kEntries - 1) * 0.5f) * kRowHeight; }             // from the middle
// How far the frame reaches to the right of the middle, so far above or below it
float Contour(float away)
{
    constexpr float kHalf = 148;
    return away < kHalf * 0.97f ? 172 * sqrtf(1 - (away / kHalf) * (away / kHalf)) : 30;
}
float Edge(int entry) { return std::max(Contour(fabsf(RowAt(entry))), 78.0f); }
// Of a stone. The first one is longer in a narrow picture, where its text is the longest and has the least room.
float Length(int entry, int width) { return 250 + (entry ? 0 : 8) + (entry ? 18 : 10) * Wide(width); }

Point InPicture(const Point& dot, const Place& middle) { return { middle.x + (kEye.x - dot.x) * kAcross, middle.y + (dot.y - kEye.y) * kDown }; }

// ---- The console's pictures, of colours multiplied by the alpha ----

struct Image {
    int width, height;
    std::vector<Dot> dots;
    const Dot& At(int x, int y) const { return dots[(size_t)std::clamp(y, 0, height - 1) * width + std::clamp(x, 0, width - 1)]; }
    Dot& operator()(int x, int y) { return dots[(size_t)y * width + x]; }
};

// The left part of a picture without the grain of its 256 colours, and with its edges: each dot becomes the mean of those around it that are like it.
Image Calm(const std::vector<Dot>& from, int rowLength, int width, int height)
{
    constexpr int kReach = 2, kSteps = 1024;
    constexpr float kMost = 0.08f;                      // of the difference: what is further away does not count
    static const std::vector<float> likeness = [] {
        std::vector<float> v(kSteps + 1);
        for (int i = 0; i < kSteps; i++) v[i] = expf(-(kMost * i / kSteps) / (2 * 0.065f * 0.065f));
        return v;
    }();
    float near[2 * kReach + 1][2 * kReach + 1];
    for (int y = -kReach; y <= kReach; y++) for (int x = -kReach; x <= kReach; x++) near[y + kReach][x + kReach] = expf(-(x * x + y * y) / 3.0f);
    Image to = { width, height, std::vector<Dot>((size_t)width * height) };
    ForEach(height, [&](int y) {
        for (int x = 0; x < width; x++) {
            const Dot& own = from[(size_t)y * rowLength + x];
            Dot sum = {};
            float weight = 0;
            for (int j = -kReach; j <= kReach; j++) for (int i = -kReach; i <= kReach; i++) {
                const Dot& other = from[(size_t)std::clamp(y + j, 0, height - 1) * rowLength + std::clamp(x + i, 0, rowLength - 1)];
                const float r = other.r - own.r, g = other.g - own.g, b = other.b - own.b, a = other.a - own.a;
                const float w = near[j + kReach][i + kReach] * likeness[std::min((int)((r * r + g * g + b * b + a * a) * (kSteps / kMost)), kSteps)];
                sum = sum + other * w;
                weight += w;
            }
            to(x, y) = Covered(sum * (1 / weight));
        }
    });
    return to;
}

Image Plain(const std::vector<Dot>& from, int width, int height)
{
    Image to = { width, height, from };
    for (Dot& d : to.dots) d = Covered(d);
    return to;
}

Dot Within(Dot d) { d.a = std::clamp(d.a, 0.0f, 1.0f); return { std::clamp(d.r, 0.0f, d.a), std::clamp(d.g, 0.0f, d.a), std::clamp(d.b, 0.0f, d.a), d.a }; }

// A little steeper edges, for a picture that is shown larger than it is. The alpha stays.
Image Sharper(const Image& from, float by)
{
    constexpr float kBeside = 0.155f, kOwn = 1 - 2 * kBeside;
    Image across = from, to = from;
    ForEach(from.height, [&](int y) { for (int x = 0; x < from.width; x++) across(x, y) = from.At(x, y) * kOwn + (from.At(x - 1, y) + from.At(x + 1, y)) * kBeside; });
    ForEach(from.height, [&](int y) {
        for (int x = 0; x < from.width; x++) {
            const Dot soft = across.At(x, y) * kOwn + (across.At(x, y - 1) + across.At(x, y + 1)) * kBeside, &own = from.At(x, y);
            to(x, y) = { own.r + (own.r - soft.r) * by, own.g + (own.g - soft.g) * by, own.b + (own.b - soft.b) * by, own.a };
        }
    });
    return to;
}

// Every dot of a picture from a place in the image that depends on its column and row alone. column(i), row(j): in dots of the image, 0.5 is the middle of the first one
template <class Column, class RowOf> std::vector<Dot> Sampled(const Image& image, int width, int height, Column column, RowOf row)
{
    std::vector<Taps> across(width);
    for (int i = 0; i < width; i++) across[i] = TapsAt(column(i) - 0.5f);
    std::vector<Dot> dots((size_t)width * height), wide((size_t)width * image.height);
    ForEach(image.height, [&](int y) {
        for (int i = 0; i < width; i++) {
            const Taps& t = across[i];
            wide[(size_t)y * width + i] = image.At(t.first, y) * t.weights[0] + image.At(t.first + 1, y) * t.weights[1] + image.At(t.first + 2, y) * t.weights[2] + image.At(t.first + 3, y) * t.weights[3];
        }
    });
    ForEach(height, [&](int j) {
        const Taps down = TapsAt(row(j) - 0.5f);
        const Dot* rows[4];
        for (int k = 0; k < 4; k++) rows[k] = &wide[(size_t)std::clamp(down.first + k, 0, image.height - 1) * width];
        for (int i = 0; i < width; i++) dots[(size_t)j * width + i] = Within(rows[0][i] * down.weights[0] + rows[1][i] * down.weights[1] + rows[2][i] * down.weights[2] + rows[3][i] * down.weights[3]);
    });
    return dots;
}

Picture Enlarged(const Image& image, int times, float sharper)
{
    Canvas canvas({ 0, 0, (float)(image.width * times / kFiner), (float)(image.height * times / kFiner) });
    const auto place = [&](int i) { return (i + 0.5f) / times; };
    canvas.dots = Sampled(Sharper(image, sharper), canvas.width, canvas.height, place, place);
    return Finish(canvas);
}

// ---- The wheel ----

Part PartOf(const Canvas& canvas) { return { (int)canvas.area.left * kFiner, (int)canvas.area.top * kFiner, canvas.width, canvas.height }; }

template <size_t N> Mask Cut(const Point (&line)[N], const Place& middle, const Part& part, float soft)
{
    Point points[N];
    for (size_t i = 0; i < N; i++) points[i] = InPicture(line[i], middle);
    return Blurred(Inside(points, N, part), soft);
}

// The shadow of something, so far to the right and down. What touches the left or the upper edge goes on there.
Mask Shadow(const Mask& of, float right, float down, float soft)
{
    Mask moved(of.part);
    const int x = (int)lroundf(right * kFiner), y = (int)lroundf(down * kFiner), top = of.part.top;
    for (int j = 0; j < of.part.height; j++) for (int i = 0; i < of.part.width; i++) moved.Row(top + j)[i] = of.Row(top + std::max(j - y, 0))[std::max(i - x, 0)];
    return Blurred(moved, soft);
}

void MakeWheel(const Console& console, const Place& middle, Pictures* made)
{
    Image stones = Sharper(Calm(console.painting, kPaintingSize, kColumns, kPaintingSize), 0.45f);
    // Solid, so that the level does not shine through, but for the glass of the eye
    ForEach(kPaintingSize, [&](int y) {
        for (int x = 0; x < kColumns; x++) {
            Dot& d = stones(x, y);
            const float right = (x + 0.5f - 259) / 96, down = (y + 0.5f - kEye.y) / 104;
            d = Within(d) * (right * right + down * down < 1.03f * 1.03f ? 0.7f : 1 / std::max(d.a, 0.5f));
        }
    });
    // The edge is broken and not cut: light dots stand out, dark ones fall back
    Image rough = { kColumns, kPaintingSize, std::vector<Dot>((size_t)kColumns * kPaintingSize) };
    {
        Mask light({ 0, 0, kColumns, kPaintingSize });
        for (size_t i = 0; i < light.values.size(); i++) light.values[i] = (stones.dots[i].r + stones.dots[i].g + stones.dots[i].b) / 3;
        const Mask fine = Blurred(light, 0.8f / kFiner), wide = Blurred(light, 5.0f / kFiner);
        for (size_t i = 0; i < light.values.size(); i++) rough.dots[i].r = fine.values[i] - wide.values[i];
    }
    const Point corner = InPicture({ kWheel[20].x, 0 }, middle);
    Canvas wheel({ 0, 0, 2 * ceilf(corner.x / 2) + 24, 480 });
    const auto column = [&](int i) { return kEye.x - (wheel.X(i) - middle.x) / kAcross; };
    const auto row = [&](int j) { return kEye.y + (wheel.Y(j) - middle.y) / kDown; };
    const std::vector<Dot> dots = Sampled(stones, wheel.width, wheel.height, column, row);
    std::vector<int> columns(wheel.width);
    for (int i = 0; i < wheel.width; i++) columns[i] = std::clamp((int)column(i), 0, kColumns - 1);
    const Part all = PartOf(wheel);
    Mask edge = Cut(kWheel, middle, all, 1.9f);
    ForEach(wheel.height, [&](int j) {
        const int y = std::clamp((int)row(j), 0, kPaintingSize - 1);
        float* values = edge.Row(j);
        for (int i = 0; i < wheel.width; i++) values[i] = std::clamp((values[i] + std::clamp(rough.At(columns[i], y).r * 2.6f, -0.40f, 0.03f) - 0.5f) * 5, 0.0f, 1.0f);
    });
    edge = Blurred(edge, 0.35f);
    const Mask inner = Blurred(edge, 2.5f), falls = Shadow(edge, 5.3f, 5.3f, 6.2f);
    Mask rim(all);                                      // the light from above
    constexpr int kRim = 4;
    for (int j = kRim; j < wheel.height; j++) for (int i = 0; i < wheel.width; i++) rim.Row(j)[i] = std::max(edge.Row(j)[i] - edge.At(i + kRim, j - kRim), 0.0f);
    rim = Blurred(rim, 0.6f);
    ForEach(wheel.height, [&](int j) {
        for (int i = 0; i < wheel.width; i++) {
            const Dot& d = dots[(size_t)j * wheel.width + i];
            const float part = edge.Row(j)[i], light = rim.Row(j)[i], dark = 0.25f + 0.75f * std::clamp((inner.Row(j)[i] - 0.5f) * 2, 0.0f, 1.0f) + light;
            Dot lit = Dot { std::min(d.r * dark + light * 0.10f, 1.0f), std::min(d.g * dark + light * 0.15f, 1.0f), std::min(d.b * dark + light * 0.16f, 1.0f), d.a } * part;
            lit.a += (1 - lit.a) * falls.Row(j)[i] * 0.55f;
            wheel.dots[(size_t)j * wheel.width + i] = lit;
        }
    });

    const Point tip = InPicture({ 101, 0 }, middle);
    Canvas frame({ 0, 54, 2 * ceilf(tip.x / 2) + 20, 366 });
    Mask cut = Cut(kFrame, middle, PartOf(frame), 0.8f);
    for (float& value : cut.values) value = std::clamp((value - 0.35f) * 2.2f, 0.0f, 1.0f);
    const Mask within = Blurred(cut, 2.5f), below = Shadow(cut, 4.4f, 2.7f, 4);
    const int top = (int)frame.area.top * kFiner;
    ForEach(frame.height, [&](int j) {
        for (int i = 0; i < frame.width; i++) {
            const float part = cut.Row(top + j)[i], dark = 0.25f + 0.75f * std::clamp((within.Row(top + j)[i] - 0.5f) * 2, 0.0f, 1.0f);
            Dot d = Darker(dots[(size_t)(top + j) * wheel.width + i], dark) * part;
            d.a += (1 - d.a) * (1 - part) * below.Row(top + j)[i] * 0.75f;
            frame.dots[(size_t)j * frame.width + i] = d;
        }
    });
    made->wheel = Finish(wheel);
    made->frame = Finish(frame);
}

// ---- The stones of the entries ----

// The colour that a stone has where it is so bright
struct Ramp {
    std::vector<float> lights;
    std::vector<Dot> colours;
    float middle = 0;                                   // the brightness of the part that a text lies on

    explicit Ramp(const std::vector<Dot>& stone) : lights(1), colours(1, Dot {})
    {
        std::vector<Dot> dots;
        for (const Dot& d : stone) if (d.a > 0.5f) dots.push_back(d);
        std::sort(dots.begin(), dots.end(), [](const Dot& a, const Dot& b) { return Light(a) < Light(b); });
        const size_t count = std::max<size_t>(40, dots.size() / 60);
        for (size_t i = 0; i + count / 2 < dots.size(); i += count) {
            const size_t end = std::min(i + count, dots.size());
            Dot sum = {};
            for (size_t k = i; k < end; k++) sum = sum + dots[k] * (1.0f / (end - i));
            lights.push_back(Light(sum));
            colours.push_back(sum);
        }
        float covered = 0;
        for (int y = 14; y < 48; y++) for (int x = 120; x < 205; x++) {
            const Dot& d = stone[(size_t)y * kStoneWidth + x];
            middle += Light(d) * d.a;
            covered += d.a;
        }
        middle /= std::max(covered, 1e-3f);
    }
    Dot At(float light) const
    {
        const size_t i = std::upper_bound(lights.begin(), lights.end(), light) - lights.begin();
        if (i == lights.size()) return colours.back() + Dot { 1, 1, 1, 0 } * ((light - lights.back()) * 0.8f);
        return Mix(colours[i - 1], colours[i], (light - lights[i - 1]) / std::max(lights[i] - lights[i - 1], 1e-6f));
    }
};

Image MakeStone(const Console& console, const Ramp (&ramps)[3][2], int entry, bool lit)
{
    const Colour shape = kLook[entry].shape, colour = kLook[entry].colour;
    Image stone = Sharper(Calm(console.stones[shape][lit], kStoneWidth, kStoneWidth, kStoneHeight), 0.55f);
    std::vector<float> alphas;
    for (const Dot& d : stone.dots) alphas.push_back(d.a);
    std::nth_element(alphas.begin(), alphas.begin() + alphas.size() * 7 / 10, alphas.end());
    const float solid = 1 / std::max(alphas[alphas.size() * 7 / 10], 1e-3f), gain = ramps[colour][lit].middle / std::max(ramps[shape][lit].middle, 1e-3f);
    for (int y = 0; y < kStoneHeight; y++) for (int x = 0; x < kStoneWidth; x++) {
        Dot& d = stone(x, y);
        d = Within(d) * solid;
        d = { std::min(d.r, 1.0f), std::min(d.g, 1.0f), std::min(d.b, 1.0f), std::min(d.a, 1.0f) };
        if (shape != colour) {
            const float alpha = d.a;
            d = ramps[colour][lit].At(Light(Uncovered(d)) * gain) * alpha;
            d.a = alpha;
        }
        // The red one does not get darker towards the wheel by itself.
        const float dark = shape == kRed ? powf(std::clamp((x - kStone[kRed].left) / 95, 0.12f, 1.0f), 0.8f) : 1;
        d = Within(Darker(d, (lit && colour != kPurple ? 1.22f : 1) * dark));
    }
    return stone;
}

// From the painted stone on the screen back to the original dots, for drawing and for the pointer.
// The broken end keeps its proportions. The dark part under the wheel stretches as far as it needs to.
struct StoneMap {
    const Stone& stone;
    float high, scale, joint, far, first, right, left;

    StoneMap(int entry, int width, float shift) : stone(kStone[kLook[entry].shape])
    {
        const Place middle = MiddleOfWheel(width);
        const float length = Length(entry, width);
        high = kStoneSize / (stone.bottom - stone.top);
        scale = length / (stone.right - stone.left);
        joint = stone.left + (stone.right - stone.left) * 0.42f;
        far = StoneArea(entry, width).left;
        first = middle.y + RowAt(entry) - (stone.bottom + stone.top) * 0.5f * high;
        right = middle.x + Edge(entry) - 22 + length + shift;
        left = right - (stone.right - joint) * scale;
    }

    float X(float x) const { return x >= left ? stone.right - (right - x) / scale : stone.left + 6 + (joint - stone.left - 6) * std::clamp((x - far) / (left - far), 0.0f, 1.0f); }
    float Y(float y) const { return (y - first) / high; }
};

Picture MakeEntry(const Image (&images)[2], int entry, int width)
{
    const Area area = StoneArea(entry, width);
    const Place middle = MiddleOfWheel(width);
    Canvas both({ area.left, 0, area.width, 2 * area.height });
    for (int lit = 0; lit < 2; lit++) {
        const Canvas one(area);
        const StoneMap map(entry, width, kPush * lit);
        const std::vector<Dot> dots = Sampled(images[lit], one.width, one.height, [&](int i) { return map.X(one.X(i)); }, [&](int j) { return map.Y(one.Y(j)); });
        Mask covers({ 0, 0, one.width, one.height });
        for (int j = 0; j < one.height; j++) for (int i = 0; i < one.width; i++) {
            const float across = (one.X(i) - middle.x) / 152, down = (one.Y(j) - middle.y) / 128;
            const float y = map.Y(one.Y(j));
            // It ends under the band of the frame, and does not show in the eye.
            covers.Row(j)[i] = y < 0 || y > kStoneHeight ? 0 : std::clamp((sqrtf(across * across + down * down) - 1) * 60, 0.0f, 1.0f);
        }
        Mask alpha = covers;
        for (size_t i = 0; i < alpha.values.size(); i++) alpha.values[i] *= dots[i].a;
        const Mask falls = Shadow(alpha, 2.7f, 4, 3.1f);
        Dot* to = &both.dots[(size_t)lit * one.height * one.width];
        for (size_t i = 0; i < dots.size(); i++) {
            to[i] = dots[i] * covers.values[i];
            to[i].a += (1 - to[i].a) * falls.values[i] * 0.6f;
        }
    }
    return Finish(both);
}
}

Place MiddleOfWheel(int width) { return { -74 + 66 * Wide(width), kMiddle }; }

Area StoneArea(int entry, int width)
{
    const float middle = MiddleOfWheel(width).x, away = fabsf(RowAt(entry));
    const float under = middle + Contour(away + kStoneSize / 2 + 3) - 24, left = floorf(under < middle + 60 ? -30 : under);       // where the lower or the upper corner is under the frame, too
    const float right = middle + Edge(entry) - 22 + Length(entry, width) + kPush + 14;
    return { left, floorf(kMiddle + RowAt(entry)) - 32, 2 * ceilf((right - left) / 2), 76 };
}

Place TextPlace(int entry, int width) { return { MiddleOfWheel(width).x + Edge(entry) + 39 + 7 * Wide(width), kMiddle + RowAt(entry) - 1 }; }       // the stones are shorter in a narrow picture

Area LogoArea(int width)
{
    const float wide = Wide(width), across = 456 + 158 * wide;
    return { width - 163 - 55 * wide - across / 2, 140 + 38 * wide - across / 4, across, across / 2 };
}

float AngleTo(int entry, int width)
{
    // In a narrow picture the wheel is further out of it, and the crystal has to stay in sight at the first and the last entry, all of it
    const float wide = Wide(width), most = 28 + 40 * wide;
    return std::clamp(atan2f(RowAt(entry), Edge(entry) + 5) * (180 / 3.14159265f) * (0.7f + 0.3f * wide), -most, most);
}

bool IsAtStone(const Console& console, int entry, float shift, float x, float y, int width)
{
    const Place middle = MiddleOfWheel(width);
    if (fabsf(y - middle.y - RowAt(entry)) > kStoneSize / 2 + 1) return false;
    const StoneMap map(entry, width, shift);
    if (x < map.far || x > map.right) return false;
    const int u = int(map.X(x)), v = int(map.Y(y));
    if (u < 0 || u >= kStoneWidth || v < 0 || v >= kStoneHeight || console.stones[kLook[entry].shape][0][v * kStoneWidth + u].a < 0.35f) return false;
    const Point dot = { kEye.x - (x - middle.x) / kAcross, kEye.y + (y - middle.y) / kDown };
    if (IsInside(kFrame, std::size(kFrame), dot.x, dot.y)) return false;
    const float across = (x - middle.x) / 152, down = (y - middle.y) / 128;
    return across * across + down * down > 1;
}

Pictures Make(const Console& console, int width)
{
    Pictures made = {};
    made.width = width;
    MakeWheel(console, MiddleOfWheel(width), &made);
    const Ramp ramps[3][2] = { { Ramp(console.stones[kBlue][0]), Ramp(console.stones[kBlue][1]) }, { Ramp(console.stones[kPurple][0]), Ramp(console.stones[kPurple][1]) },
        { Ramp(console.stones[kRed][0]), Ramp(console.stones[kRed][1]) } };
    for (int i = 0; i < kEntries; i++) made.stones[i] = MakeEntry({ MakeStone(console, ramps, i, false), MakeStone(console, ramps, i, true) }, i, width);
    made.crystal = Enlarged(Plain(console.crystal, kCrystalSize, kCrystalSize), 2, 0.5f);
    return made;
}
}
