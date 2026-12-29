#include "painting.h"

namespace painting {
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

bool IsInside(const Point* points, int count, float x, float y)
{
    bool inside = false;
    for (int i = 0; i < count; i++) {
        const Point &a = points[i], &b = points[(i + 1) % count];
        if ((a.y <= y) != (b.y <= y) && x < a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y)) inside = !inside;
    }
    return inside;
}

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
}
