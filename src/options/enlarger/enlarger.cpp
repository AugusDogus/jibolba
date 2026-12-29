#include "enlarger.h"
#include <algorithm>
#include <stddef.h>
#include <string.h>

namespace enlarger {
namespace {
// The numbers of the network as CMake writes them out, two of 16 bits in each: for each layer the weights [to][from][row][column], what is added to each
// channel, and what a channel is multiplied by where it is below 0 (not in the last layer).
const unsigned kNumbers[] = {
#include "enlarger_numbers.inc"
};
constexpr int kLayers = 18, kChannels = 64, kDots = 3 * kTimes * kTimes;
constexpr int From(int layer) { return layer ? kChannels : 3; }
constexpr int To(int layer) { return layer < kLayers - 1 ? kChannels : kDots; }
constexpr size_t CountNumbers()
{
    size_t n = 0;
    for (int l = 0; l < kLayers; l++) n += (size_t)To(l) * (From(l) * 9 + (l < kLayers - 1 ? 2 : 1));
    return n;
}
static_assert(sizeof kNumbers == CountNumbers() * 2);

float Number(size_t i)
{
    const unsigned half = kNumbers[i / 2] >> (i % 2 * 16) & 0xFFFF, exponent = half >> 10 & 31, digits = half & 0x3FF;
    const float size = exponent ? (float)(digits | 0x400) * (float)(1u << exponent) / (1 << 25) : (float)digits / (1 << 24);
    return half & 0x8000 ? -size : size;
}

typedef float Four __attribute__((vector_size(16)));
typedef float Eight __attribute__((vector_size(32)));
template <class V> inline __attribute__((always_inline)) V At(const float* p) { V v; memcpy(&v, p, sizeof v); return v; }

// Two vectors V of the channels to come, for so many dots beside each other. rows: the first of the three dots above, beside and below the first one.
// weights: for each number of the nine dots, those of the two vectors
template <class V, int Dots> inline __attribute__((always_inline)) void Block(const float* const* rows, int from, const float* weights, const float* added, float* to, int toStep)
{
    constexpr int kLanes = sizeof(V) / sizeof(float);
    V sums[Dots][2];
    for (int d = 0; d < Dots; d++) { sums[d][0] = At<V>(added); sums[d][1] = At<V>(added + kLanes); }
    for (int row = 0; row < 3; row++) {
        const float* in = rows[row];
        for (int k = 0; k < 3 * from; k++, in++, weights += 2 * kLanes) {
            const V first = At<V>(weights), second = At<V>(weights + kLanes);
            for (int d = 0; d < Dots; d++) {
                const float x = in[d * from];
                sums[d][0] += first * x;
                sums[d][1] += second * x;
            }
        }
    }
    for (int d = 0; d < Dots; d++) memcpy(to + d * toStep, sums[d], sizeof sums[d]);
}

template <class V, int Dots> inline __attribute__((always_inline)) void Convolve(const float* const* rows, int from, const float* weights, const float* added, float* to, int channels, int width)
{
    constexpr int kWide = 2 * sizeof(V) / sizeof(float);
    for (int c = 0; c < channels; c += kWide) {
        const float* own = weights + (size_t)c * from * 9;
        int x = 0;
        for (; x + Dots <= width; x += Dots) {
            const float* at[] = { rows[0] + x * from, rows[1] + x * from, rows[2] + x * from };
            Block<V, Dots>(at, from, own, added + c, to + x * channels + c, channels);
        }
        for (; x < width; x++) {
            const float* at[] = { rows[0] + x * from, rows[1] + x * from, rows[2] + x * from };
            Block<V, 1>(at, from, own, added + c, to + x * channels + c, channels);
        }
    }
}

typedef void (*Convolution)(const float* const* rows, int from, const float* weights, const float* added, float* to, int channels, int width);
void ByFour(const float* const* rows, int from, const float* weights, const float* added, float* to, int channels, int width) { Convolve<Four, 4>(rows, from, weights, added, to, channels, width); }
#if defined(__x86_64__)
__attribute__((target("avx"))) void ByEight(const float* const* rows, int from, const float* weights, const float* added, float* to, int channels, int width) { Convolve<Eight, 6>(rows, from, weights, added, to, channels, width); }
#endif

// The picture goes through all layers row by row, and each keeps the last three only. Beyond the edges all is 0.
struct Layer {
    int from, to;
    std::vector<float> weights, added, below;
    std::vector<float> rows[3], made;
    int count = 0;                              // of the rows that have come
};

struct Network {
    Convolution convolution = ByFour;
    int lanes = 8, width;
    Layer layers[kLayers];
    std::vector<float> result;

    explicit Network(int width) : width(width)
    {
#if defined(__x86_64__)
        if (__builtin_cpu_supports("avx")) { convolution = ByEight; lanes = 16; }
#endif
        size_t n = 0;
        for (int l = 0; l < kLayers; l++) {
            Layer& layer = layers[l];
            const int from = layer.from = From(l), to = layer.to = To(l);
            layer.weights.resize((size_t)to * from * 9);
            for (int t = 0; t < to; t++) for (int f = 0; f < from; f++) for (int k = 0; k < 9; k++)
                layer.weights[(size_t)(t / lanes * lanes) * from * 9 + (size_t)(k * from + f) * lanes + t % lanes] = Number(n++);
            for (int t = 0; t < to; t++) layer.added.push_back(Number(n++));
            if (l < kLayers - 1) for (int t = 0; t < to; t++) layer.below.push_back(Number(n++));
            for (auto& row : layer.rows) row.resize((size_t)(width + 2) * from);
            layer.made.resize((size_t)width * to);
        }
    }

    // One more row for this layer, 0: there are no more
    void Take(int l, const float* row)
    {
        if (l == kLayers) { result.insert(result.end(), row, row + (size_t)width * kDots); return; }
        Layer& layer = layers[l];
        std::vector<float>& last = layer.rows[layer.count++ % 3];
        if (row) std::copy_n(row, (size_t)width * layer.from, last.begin() + layer.from);
        else std::fill(last.begin(), last.end(), 0.0f);
        if (layer.count < 2) return;
        const float* rows[3];
        for (int k = 0; k < 3; k++) rows[k] = layer.rows[(layer.count + k) % 3].data();
        convolution(rows, layer.from, layer.weights.data(), layer.added.data(), layer.made.data(), layer.to, width);
        if (!layer.below.empty()) for (size_t i = 0; i < layer.made.size(); i++) layer.made[i] = layer.made[i] < 0 ? layer.made[i] * layer.below[i % kChannels] : layer.made[i];
        Take(l + 1, layer.made.data());
    }
};
}

std::vector<float> Enlarge(const std::vector<float>& colours, int width, int height)
{
    Network network(width);
    for (int y = 0; y < height; y++) network.Take(0, &colours[(size_t)y * width * 3]);
    for (int l = 0; l < kLayers; l++) network.Take(l, 0);
    // What comes out is the difference to the picture with larger dots, 4 by 4 of them for each and one colour after the other.
    std::vector<float> larger((size_t)width * height * kDots);
    const int across = width * kTimes;
    for (int y = 0; y < height * kTimes; y++) for (int x = 0; x < across; x++) for (int c = 0; c < 3; c++) {
        const size_t dot = (size_t)(y / kTimes) * width + x / kTimes;
        larger[((size_t)y * across + x) * 3 + c] = colours[dot * 3 + c] + network.result[dot * kDots + (c * kTimes + y % kTimes) * kTimes + x % kTimes];
    }
    return larger;
}
}
