#include "logo_picture.h"
#include "enlarger/enlarger.h"

namespace logo {
using namespace painting;
namespace {
constexpr int kTimes = enlarger::kTimes;

struct Plane {
    std::vector<float> values = std::vector<float>((size_t)kWidth * kHeight);
    float At(int x, int y) const { return values[(size_t)std::clamp(y, 0, kHeight - 1) * kWidth + std::clamp(x, 0, kWidth - 1)]; }
    float& operator()(int x, int y) { return values[(size_t)y * kWidth + x]; }
};

struct Box { int left, top, right, bottom; };           // without right and bottom
Box Around(const Plane& plane)
{
    Box box = { kWidth, kHeight, 0, 0 };
    for (int y = 0; y < kHeight; y++) for (int x = 0; x < kWidth; x++) if (plane.At(x, y) > 0) {
        box = { std::min(box.left, x), std::min(box.top, y), std::max(box.right, x + 1), std::max(box.bottom, y + 1) };
    }
    return box;
}

// Each dot takes the largest value, or the mean, of the nine around it.
Plane Wider(const Plane& of, bool mean)
{
    Plane to;
    for (int y = 0; y < kHeight; y++) for (int x = 0; x < kWidth; x++) {
        float most = 0, sum = 0;
        for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { most = std::max(most, of.At(x + i, y + j)); sum += of.At(x + i, y + j); }
        to(x, y) = mean ? sum / 9 : most;
    }
    return to;
}

// 1 where the alpha ends at once, as at the orange splash, and 0 where it fades, as in the glow and the water
Plane Hardness(const Plane& alpha)
{
    Plane steps;
    for (int y = 0; y < kHeight; y++) for (int x = 0; x < kWidth; x++) for (int k = 0; k < 4; k++)
        steps(x, y) = std::max(steps(x, y), fabsf(alpha.At(x, y) - alpha.At(x + (k == 0) - (k == 1), y + (k == 2) - (k == 3))));
    Plane hard = Wider(Wider(steps, false), true);
    for (float& v : hard.values) v = std::clamp((v - 0.42f) / 0.2f, 0.0f, 1.0f);
    return hard;
}

// The disc has a light ground behind the logo, and the dots at a hard edge are mixed with white. Both would show as a pale line, so the white is taken out there, and
// the ground gets the colours of what is next to it.
std::vector<Dot> WithoutGround(const std::vector<Dot>& console, const Plane& alpha, const Plane& hard)
{
    constexpr int kReach = 24;                          // further out than the enlarger looks from any dot that is seen
    std::vector<Dot> dots = console;
    std::vector<char> known(dots.size());
    for (size_t i = 0; i < dots.size(); i++) {
        const float a = alpha.values[i], part = 1 - hard.values[i] * (1 - a);
        known[i] = a > (hard.values[i] > 0 ? 0.25f : 0.06f);
        if (known[i]) dots[i] = Limited({ 1 - (1 - dots[i].r) / part, 1 - (1 - dots[i].g) / part, 1 - (1 - dots[i].b) / part, a });
    }
    for (int n = 0; n < kReach; n++) {
        const std::vector<char> before = known;
        for (int y = 0; y < kHeight; y++) for (int x = 0; x < kWidth; x++) {
            const size_t own = (size_t)y * kWidth + x;
            if (before[own]) continue;
            Dot sum = {};
            int count = 0;
            for (int v = std::max(y - 1, 0); v <= std::min(y + 1, kHeight - 1); v++) for (int u = std::max(x - 1, 0); u <= std::min(x + 1, kWidth - 1); u++)
                if (const size_t i = (size_t)v * kWidth + u; before[i]) { sum = sum + dots[i]; count++; }
            if (count) { dots[own] = sum * (1.0f / count); known[own] = 1; }
        }
    }
    for (size_t i = 0; i < dots.size(); i++) if (!known[i]) dots[i] = { 1, 1, 1, 0 };
    return dots;
}

// A part of the logo through the network, on two threads where there are enough. colour(x, y) gives the console's dots, `put` gets the new ones.
template <class Colour, class Put> void Enlarge(const Box& box, const Colour& colour, const Put& put)
{
    constexpr int kMargin = 4, kOverlap = 18;           // rows that the network looks up and down
    const int bands = std::thread::hardware_concurrency() >= 4 ? 2 : 1, width = box.right - box.left + 2 * kMargin, height = box.bottom - box.top;
    const auto band = [&](int b) {
        const int first = box.top + height * b / bands, last = box.top + height * (b + 1) / bands;
        const int top = b ? first - kOverlap : first - kMargin, bottom = b < bands - 1 ? last + kOverlap : last + kMargin;
        std::vector<float> dots;
        for (int y = top; y < bottom; y++) for (int x = 0; x < width; x++) {
            const Dot d = colour(std::clamp(box.left - kMargin + x, 0, kWidth - 1), std::clamp(y, 0, kHeight - 1));
            dots.insert(dots.end(), { d.r, d.g, d.b });
        }
        const std::vector<float> larger = enlarger::Enlarge(dots, width, bottom - top);
        for (int y = first * kTimes; y < last * kTimes; y++) for (int x = box.left * kTimes; x < box.right * kTimes; x++)
            put(x, y, &larger[((size_t)(y - top * kTimes) * width * kTimes + x - (box.left - kMargin) * kTimes) * 3]);
    };
    std::thread other;
    if (bands > 1) other = std::thread(band, 1);
    band(0);
    if (bands > 1) other.join();
}

// Between the dots, as softly as it can be: a cubic B-spline
float Softly(const Plane& plane, int x, int y)
{
    const auto weights = [](float t, float (&w)[4]) {
        w[0] = (1 - t) * (1 - t) * (1 - t) / 6;
        w[1] = ((3 * t - 6) * t * t + 4) / 6;
        w[3] = t * t * t / 6;
        w[2] = 1 - w[0] - w[1] - w[3];
    };
    const float u = (x + 0.5f) / kTimes - 0.5f, v = (y + 0.5f) / kTimes - 0.5f;
    const int i = (int)floorf(u), j = (int)floorf(v);
    float across[4], down[4], sum = 0;
    weights(u - i, across);
    weights(v - j, down);
    for (int b = 0; b < 4; b++) for (int a = 0; a < 4; a++) sum += plane.At(i - 1 + a, j - 1 + b) * across[a] * down[b];
    return sum;
}
}

Picture Make(const std::vector<Dot>& console)
{
    Plane alpha;
    for (size_t i = 0; i < console.size(); i++) alpha.values[i] = console[i].a;
    const Plane hard = Hardness(alpha);
    const std::vector<Dot> dots = WithoutGround(console, alpha, hard);
    Canvas canvas({ 0, 0, (float)(kWidth * kTimes / kFiner), (float)(kHeight * kTimes / kFiner) });
    // The network would make a hard band of the glow, so it has only the edges that are hard.
    for (int y = 0; y < canvas.height; y++) for (int x = 0; x < canvas.width; x++) canvas.dots[(size_t)y * canvas.width + x].a = Softly(alpha, x, y);
    Enlarge(Around(hard), [&](int x, int y) { const float a = alpha.At(x, y); return Dot { a, a, a, 1 }; }, [&](int x, int y, const float* larger) {
        float& a = canvas.dots[(size_t)y * canvas.width + x].a;
        a = std::clamp(a + (larger[1] - a) * Softly(hard, x, y), 0.0f, 1.0f);
    });
    Enlarge(Around(alpha), [&](int x, int y) { return dots[(size_t)y * kWidth + x]; }, [&](int x, int y, const float* larger) {
        Dot& d = canvas.dots[(size_t)y * canvas.width + x];
        d = Covered(Limited({ larger[0], larger[1], larger[2], d.a }));
    });
    return Finish(canvas);
}
}
