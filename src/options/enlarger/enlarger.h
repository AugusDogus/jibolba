#pragma once
// Makes a drawn picture four times as wide and high, with the network "realesr-animevideov3" of Real-ESRGAN: it takes the grain out, and edges come out smooth and
// sharp. 18 convolutions with 64 channels and nothing else, so this is all the code that it needs. animevideov3_x4.f16 has its numbers, licence_realesrgan.txt its
// licence. Any thread can call it, and it works on that one alone: about four seconds for 100,000 dots on a processor of 2020, and twice that without AVX.
#include <vector>

namespace enlarger {
constexpr int kTimes = 4;
// Red, green and blue of each dot, 0 to 1, the top row first. The result can go a little beyond that.
std::vector<float> Enlarge(const std::vector<float>& colours, int width, int height);
}
