// The console's maths functions, bit for bit the same on every system.
//
// After newlib 1.8.2 (libm/math: ef_*.c, kf_*.c, sf_*.c), whose notice is:
//   Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
//   Developed at SunPro, a Sun Microsystems, Inc. business. Permission to use, copy, modify, and distribute this software is freely granted,
//   provided that this notice is preserved.
//
// The console's compiler made one instruction of most products that are added to something, and these round once, not twice. Madd and Msub stand
// exactly where the console's program has fmadds and fmsubs; everything else rounds after each step. So a formula here must not be rearranged, and
// the file must be compiled with -ffp-contract=off. tests/libc compares it with the translated program.
#include "game_libc.h"
#include <bit>
#include <cmath>
#include <limits>
#include <stdint.h>

namespace {
int32_t Bits(float x) { return std::bit_cast<int32_t>(x); }
float FromBits(uint32_t bits) { return std::bit_cast<float>(bits); }
float Head(float x) { return FromBits(Bits(x) & 0xFFFFF000); }          // the leading 12 bits of the fraction
constexpr int32_t kAbs = 0x7FFFFFFF, kInfinity = 0x7F800000, kOne = 0x3F800000;
constexpr float kNaN = std::numeric_limits<float>::quiet_NaN(), kInf = std::numeric_limits<float>::infinity();

// a * b is exact in a double.
float Madd(float a, float b, float c) { return (float)((double)a * b + c); }
float Msub(float a, float b, float c) { return (float)((double)a * b - c); }

// c[0] + z * (c[1] + z * (c[2] + ...))
template <int N> float Poly(float z, const float (&c)[N])
{
    float sum = c[N - 1];
    for (int i = N - 2; i >= 0; i--) sum = Madd(z, sum, c[i]);
    return sum;
}

float Scalbn(float x, int n)
{
    int32_t bits = Bits(x);
    int k = (bits >> 23) & 0xFF;
    if (k == 0) {                                                       // 0 or subnormal
        if (!(bits & kAbs)) return x;
        x *= 33554432.0f;
        bits = Bits(x);
        k = ((bits >> 23) & 0xFF) - 25;
        if (n < -50000) return 1.0e-30f;                                // as the console: the factor x is lost here
    }
    if (k == 0xFF) return x + x;
    k += n;
    if (k > 254) return copysignf(1.0e30f, x) * 1.0e30f;
    if (k > 0) return FromBits((bits & 0x807FFFFF) | (uint32_t)k << 23);
    if (k <= -25) return n > 50000 ? copysignf(1.0e30f, x) * 1.0e30f : copysignf(1.0e-30f, x) * 1.0e-30f;
    return FromBits((bits & 0x807FFFFF) | (uint32_t)(k + 25) << 23) * 2.9802322388e-08f;
}

// ---- Sine, cosine, tangent ----
// 2/pi in pieces of 8 bits
const int32_t kTwoOverPi[198] = {
    0xA2, 0xF9, 0x83, 0x6E, 0x4E, 0x44, 0x15, 0x29, 0xFC, 0x27, 0x57, 0xD1, 0xF5, 0x34, 0xDD, 0xC0, 0xDB, 0x62,
    0x95, 0x99, 0x3C, 0x43, 0x90, 0x41, 0xFE, 0x51, 0x63, 0xAB, 0xDE, 0xBB, 0xC5, 0x61, 0xB7, 0x24, 0x6E, 0x3A,
    0x42, 0x4D, 0xD2, 0xE0, 0x06, 0x49, 0x2E, 0xEA, 0x09, 0xD1, 0x92, 0x1C, 0xFE, 0x1D, 0xEB, 0x1C, 0xB1, 0x29,
    0xA7, 0x3E, 0xE8, 0x82, 0x35, 0xF5, 0x2E, 0xBB, 0x44, 0x84, 0xE9, 0x9C, 0x70, 0x26, 0xB4, 0x5F, 0x7E, 0x41,
    0x39, 0x91, 0xD6, 0x39, 0x83, 0x53, 0x39, 0xF4, 0x9C, 0x84, 0x5F, 0x8B, 0xBD, 0xF9, 0x28, 0x3B, 0x1F, 0xF8,
    0x97, 0xFF, 0xDE, 0x05, 0x98, 0x0F, 0xEF, 0x2F, 0x11, 0x8B, 0x5A, 0x0A, 0x6D, 0x1F, 0x6D, 0x36, 0x7E, 0xCF,
    0x27, 0xCB, 0x09, 0xB7, 0x4F, 0x46, 0x3F, 0x66, 0x9E, 0x5F, 0xEA, 0x2D, 0x75, 0x27, 0xBA, 0xC7, 0xEB, 0xE5,
    0xF1, 0x7B, 0x3D, 0x07, 0x39, 0xF7, 0x8A, 0x52, 0x92, 0xEA, 0x6B, 0xFB, 0x5F, 0xB1, 0x1F, 0x8D, 0x5D, 0x08,
    0x56, 0x03, 0x30, 0x46, 0xFC, 0x7B, 0x6B, 0xAB, 0xF0, 0xCF, 0xBC, 0x20, 0x9A, 0xF4, 0x36, 0x1D, 0xA9, 0xE3,
    0x91, 0x61, 0x5E, 0xE6, 0x1B, 0x08, 0x65, 0x99, 0x85, 0x5F, 0x14, 0xA0, 0x68, 0x40, 0x8D, 0xFF, 0xD8, 0x80,
    0x4D, 0x73, 0x27, 0x31, 0x06, 0x06, 0x15, 0x56, 0xCA, 0x73, 0xA8, 0xC9, 0x60, 0xE2, 0x7B, 0xC0, 0x8C, 0x6B,
};
// The first 24 bits of n * pi/2 with the last 8 cleared, for n = 1 to 32
const int32_t kMultiplesOfHalfPi[32] = {
    0x3fc90f00, 0x40490f00, 0x4096cb00, 0x40c90f00, 0x40fb5300, 0x4116cb00, 0x412fed00, 0x41490f00,
    0x41623100, 0x417b5300, 0x418a3a00, 0x4196cb00, 0x41a35c00, 0x41afed00, 0x41bc7e00, 0x41c90f00,
    0x41d5a000, 0x41e23100, 0x41eec200, 0x41fb5300, 0x4203f200, 0x420a3a00, 0x42108300, 0x4216cb00,
    0x421d1400, 0x42235c00, 0x4229a500, 0x422fed00, 0x42363600, 0x423c7e00, 0x4242c700, 0x42490f00,
};
// pi/2 in pieces of 8 bits
const float kHalfPi[8] = {
    1.5703125000e+00f, 4.5776367188e-04f, 2.5987625122e-05f, 7.5437128544e-08f, 6.0026650317e-11f, 7.3896444519e-13f, 5.3845816694e-15f, 5.6378512969e-18f,
};
constexpr int kTerms = 9;      // init_jk[2]: how many pieces of 2/pi are used at first
const float kHalfPiMore[2] = {8.3009228831e-20f, 3.2756352257e-22f};

// The rest of x (count pieces of 8 bits, exponent e0) divided by pi/2, in y[0] + y[1]. Returns the last three bits of the quotient.
int ReduceHuge(const float* x, float* y, int e0, int count)
{
    int32_t iq[20];
    float f[20], fq[20], q[20];
    const int last = count - 1;
    int jv = (e0 - 3) / 8;
    if (jv < 0) jv = 0;
    int q0 = e0 - 8 * (jv + 1);
    for (int i = 0, j = jv - last; i <= last + kTerms; i++, j++) f[i] = j < 0 ? 0.0f : (float)kTwoOverPi[j];
    auto product = [&](int i) {
        float sum = 0.0f;
        for (int j = 0; j <= last; j++) sum = Madd(x[j], f[last + i - j], sum);
        return sum;
    };
    for (int i = 0; i <= kTerms; i++) q[i] = product(i);

    int jz = kTerms, n, half;
    float z;
    for (;;) {
        z = q[jz];
        for (int i = 0, j = jz; j > 0; i++, j--) {
            float high = (float)(int32_t)(0.00390625f * z);
            iq[i] = (int32_t)(z - 256.0f * high);
            z = q[j - 1] + high;
        }
        z = Scalbn(z, q0);
        z -= 8.0f * Game__Floorf(z * 0.125f);
        n = (int32_t)z;
        z -= (float)n;
        half = 0;
        if (q0 > 0) {
            int i = iq[jz - 1] >> (8 - q0);
            n += i;
            iq[jz - 1] -= i << (8 - q0);
            half = iq[jz - 1] >> (7 - q0);
        } else if (q0 == 0) half = iq[jz - 1] >> 8;
        else if (z >= 0.5f) half = 2;
        if (half > 0) {                                                 // the rest is above one half: 1 - rest
            n++;
            bool carry = false;
            for (int i = 0; i < jz; i++) {
                int32_t j = iq[i];
                if (carry) iq[i] = 0xFF - j;
                else if (j) { carry = true; iq[i] = 0x100 - j; }
            }
            if (q0 == 1) iq[jz - 1] &= 0x7F;
            else if (q0 == 2) iq[jz - 1] &= 0x3F;
            if (half == 2) {
                z = 1.0f - z;
                if (carry) z -= Scalbn(1.0f, q0);
            }
        }
        if (z != 0.0f) break;
        int32_t any = 0;
        for (int i = jz - 1; i >= kTerms; i--) any |= iq[i];
        if (any) break;
        int more = 1;                                                   // all of it cancelled: take more pieces of 2/pi
        while (iq[kTerms - more] == 0) more++;
        for (int i = jz + 1; i <= jz + more; i++) {
            f[last + i] = (float)kTwoOverPi[jv + i];
            q[i] = product(i);
        }
        jz += more;
    }

    if (z == 0.0f) {
        jz--;
        q0 -= 8;
        while (iq[jz] == 0) { jz--; q0 -= 8; }
    } else {
        z = Scalbn(z, -q0);
        if (z >= 256.0f) {
            float high = (float)(int32_t)(0.00390625f * z);
            iq[jz] = (int32_t)(z - 256.0f * high);
            jz++;
            q0 += 8;
            iq[jz] = (int32_t)high;
        } else iq[jz] = (int32_t)z;
    }
    float unit = Scalbn(1.0f, q0);
    for (int i = jz; i >= 0; i--) {
        q[i] = unit * (float)iq[i];
        unit *= 0.00390625f;
    }
    for (int i = jz; i >= 0; i--) {
        float sum = 0.0f;
        for (int k = 0; k <= kTerms && k <= jz - i; k++) sum = Madd(k < 8 ? kHalfPi[k] : kHalfPiMore[k - 8], q[i + k], sum);
        fq[jz - i] = sum;
    }
    float sum = 0.0f;
    for (int i = jz; i >= 0; i--) sum += fq[i];
    y[0] = half ? -sum : sum;
    sum = fq[0] - sum;
    for (int i = 1; i <= jz; i++) sum += fq[i];
    y[1] = half ? -sum : sum;
    return n & 7;
}

// The rest of x divided by pi/2, in y[0] + y[1]. Returns the quotient, of which the last two bits are right.
int Reduce(float x, float* y)
{
    const int32_t hx = Bits(x), ix = hx & kAbs;
    if (ix <= 0x3f490fd8) { y[0] = x; y[1] = 0.0f; return 0; }
    if (ix < 0x4016cbe4) {                                              // below 3/4 pi
        const float sign = hx > 0 ? 1.0f : -1.0f;
        float z = x - sign * 1.5707855225e+00f, tail = sign * 1.0804334124e-05f;
        if ((ix & 0xfffffff0) == 0x3fc90fd0) { z -= sign * 1.0804273188e-05f; tail = sign * 6.0770999344e-11f; }     // close to pi/2
        y[0] = z - tail;
        y[1] = (z - y[0]) - tail;
        return hx > 0 ? 1 : -1;
    }
    if (ix <= 0x43490f80) {                                             // up to 128 * pi/2
        float t = fabsf(x);
        const int n = (int32_t)Madd(t, 6.3661980629e-01f, 0.5f);
        const float fn = (float)n;
        float r = t - fn * 1.5707855225e+00f;
        float w = fn * 1.0804334124e-05f;
        y[0] = r - w;
        if (n >= 32 || (int32_t)(ix & 0xffffff00) == kMultiplesOfHalfPi[n - 1]) {
            const int exponent = ix >> 23;
            if (exponent - ((Bits(y[0]) >> 23) & 0xFF) > 8) {
                t = r;
                w = fn * 1.0804273188e-05f;
                r = t - w;
                w = Msub(fn, 6.0770999344e-11f, (t - r) - w);
                y[0] = r - w;
                if (exponent - ((Bits(y[0]) >> 23) & 0xFF) > 25) {
                    t = r;
                    w = fn * 6.0770943833e-11f;
                    r = t - w;
                    w = Msub(fn, 6.1232342629e-17f, (t - r) - w);
                    y[0] = r - w;
                }
            }
        }
        y[1] = (r - y[0]) - w;
        if (hx >= 0) return n;
        y[0] = -y[0];
        y[1] = -y[1];
        return -n;
    }
    const int e0 = (ix >> 23) - 134;
    float z = FromBits(ix - (e0 << 23)), part[3];
    for (int i = 0; i < 2; i++) {
        part[i] = (float)(int32_t)z;
        z = (z - part[i]) * 256.0f;
    }
    part[2] = z;
    int count = 3;
    while (part[count - 1] == 0.0f) count--;
    const int n = ReduceHuge(part, y, e0, count);
    if (hx >= 0) return n;
    y[0] = -y[0];
    y[1] = -y[1];
    return -n;
}

// Sine of x + y between -pi/4 and pi/4; with tail false y is 0.
float KernelSin(float x, float y, bool tail)
{
    static const float S[5] = {8.3333337680e-03f, -1.9841270114e-04f, 2.7557314297e-06f, -2.5050759689e-08f, 1.5896910177e-10f};
    constexpr float S1 = -1.6666667163e-01f;
    if ((Bits(x) & kAbs) < 0x32000000) return x;
    const float z = x * x, v = z * x, r = Poly(z, S);
    if (!tail) return Madd(v, Madd(z, r, S1), x);
    return x - (Msub(z, Msub(y, 0.5f, v * r), y) - v * S1);
}

float KernelCos(float x, float y)
{
    static const float C[6] = {4.1666667908e-02f, -1.3888889225e-03f, 2.4801587642e-05f, -2.7557314297e-07f, 2.0875723372e-09f, -1.1359647598e-11f};
    const int32_t ix = Bits(x) & kAbs;
    if (ix < 0x32000000) return 1.0f;
    const float z = x * x, r = z * Poly(z, C), rest = Msub(z, r, x * y);
    if (ix < 0x3e99999a) return 1.0f - Msub(z, 0.5f, rest);
    const float quarter = ix > 0x3f480000 ? 0.28125f : FromBits(ix - 0x01000000);
    return (1.0f - quarter) - (Msub(z, 0.5f, quarter) - rest);
}

// Tangent of x + y between -pi/4 and pi/4, or -1 / tangent when odd.
float KernelTan(float x, float y, bool odd)
{
    static const float A[6] = {1.3333334029e-01f, 2.1869488060e-02f, 3.5920790397e-03f, 5.8804126456e-04f, 7.8179444245e-05f, -1.8558637748e-05f};
    static const float B[6] = {5.3968254477e-02f, 8.8632395491e-03f, 1.4562094584e-03f, 2.4646313977e-04f, 7.1407252108e-05f, 2.5907305826e-05f};
    constexpr float T0 = 3.3333334327e-01f;
    const int32_t hx = Bits(x), ix = hx & kAbs;
    if (ix < 0x31800000) {
        if (!odd) return x;
        return ix ? -1.0f / x : kInf;
    }
    const bool large = ix >= 0x3f2ca140;
    if (large) {
        if (hx < 0) { x = -x; y = -y; }
        x = (7.8539812565e-01f - x) + (3.7748947079e-08f - y);
        y = 0.0f;
    }
    const float z = x * x, w = z * z, s = z * x;
    const float sum = Madd(z, Poly(w, B), Poly(w, A));
    const float r = Madd(T0, s, Madd(z, Madd(s, sum, y), y));
    const float t = x + r;
    if (large) {
        const float v = odd ? -1.0f : 1.0f;
        const float half = x - (t * t / (t + v) - r);
        return (hx < 0 ? -1.0f : 1.0f) * (v - (half + half));
    }
    if (!odd) return t;
    const float a = -1.0f / t, high = Head(t), v = r - (high - x), b = Head(a);
    return Madd(a, Madd(b, v, Madd(b, high, 1.0f)), b);
}

// ---- Arc functions ----
// asin(x) = x + x * ArcRatio(x * x), the numerator and the denominator
struct Ratio { float p, q; };
Ratio ArcRatio(float z)
{
    static const float P[6] = {1.6666667163e-01f, -3.2556581497e-01f, 2.0121252537e-01f, -4.0055535734e-02f, 7.9153501429e-04f, 3.4793309169e-05f};
    static const float Q[5] = {1.0f, -2.4033949375e+00f, 2.0209457874e+00f, -6.8828397989e-01f, 7.7038154006e-02f};
    return {z * Poly(z, P), Poly(z, Q)};
}
constexpr float kHalfPiHigh = 1.5707962513e+00f, kHalfPiLow = 7.5497894159e-08f;

// (t - Head(s)^2) / (s + Head(s)): what the square root s of t lacks behind its head
float RootTail(float t, float s, float head) { return (t - head * head) / (s + head); }
}

extern "C" {
float Game__Sinf(float x)
{
    const int32_t ix = Bits(x) & kAbs;
    if (ix <= 0x3f490fd8) return KernelSin(x, 0.0f, false);
    if (ix >= kInfinity) return kNaN;
    float y[2];
    switch (Reduce(x, y) & 3) {
        case 0: return KernelSin(y[0], y[1], true);
        case 1: return KernelCos(y[0], y[1]);
        case 2: return -KernelSin(y[0], y[1], true);
        default: return -KernelCos(y[0], y[1]);
    }
}

float Game__Cosf(float x)
{
    const int32_t ix = Bits(x) & kAbs;
    if (ix <= 0x3f490fd8) return KernelCos(x, 0.0f);
    if (ix >= kInfinity) return kNaN;
    float y[2];
    switch (Reduce(x, y) & 3) {
        case 0: return KernelCos(y[0], y[1]);
        case 1: return -KernelSin(y[0], y[1], true);
        case 2: return -KernelCos(y[0], y[1]);
        default: return KernelSin(y[0], y[1], true);
    }
}

float Game__Tanf(float x)
{
    const int32_t ix = Bits(x) & kAbs;
    if (ix <= 0x3f490fda) return KernelTan(x, 0.0f, false);
    if (ix >= kInfinity) return kNaN;
    float y[2];
    const int n = Reduce(x, y);
    return KernelTan(y[0], y[1], n & 1);
}

float Game__Acosf(float x)
{
    const int32_t hx = Bits(x), ix = hx & kAbs;
    if (ix == kOne) return hx > 0 ? 0.0f : 3.1415927410e+00f;
    if (ix > kOne) return kNaN;
    if (ix < 0x3f000000) {
        if (ix <= 0x23000000) return 1.5707963705e+00f;
        const Ratio r = ArcRatio(x * x);
        return kHalfPiHigh - (x - (kHalfPiLow - x * (r.p / r.q)));
    }
    if (hx < 0) {
        const float z = (x + 1.0f) * 0.5f, s = sqrtf(z);
        const Ratio r = ArcRatio(z);
        const float half = s + Msub(r.p / r.q, s, kHalfPiLow);
        return 3.1415925026e+00f - (half + half);
    }
    const float z = (1.0f - x) * 0.5f, s = sqrtf(z), head = Head(s);
    const Ratio r = ArcRatio(z);
    const float half = head + Madd(r.p / r.q, s, RootTail(z, s, head));
    return half + half;
}

float Game__Asinf(float x)
{
    const int32_t hx = Bits(x), ix = hx & kAbs;
    if (ix == kOne) return Madd(x, kHalfPiHigh, x * kHalfPiLow);
    if (ix > kOne) return kNaN;
    if (ix < 0x3f000000) {
        if (ix < 0x32000000) return x;
        const Ratio r = ArcRatio(x * x);
        return Madd(x, r.p / r.q, x);
    }
    const float t = (1.0f - fabsf(x)) * 0.5f, s = sqrtf(t);
    const Ratio r = ArcRatio(t);
    float angle;
    if (ix >= 0x3F79999A) {
        const float half = Madd(s, r.p / r.q, s);
        angle = kHalfPiHigh - ((half + half) - kHalfPiLow);
    } else {
        constexpr float kQuarterPi = 7.8539818525e-01f;
        const float head = Head(s), c = RootTail(t, s, head);
        angle = kQuarterPi - (Msub(s + s, r.p / r.q, kHalfPiLow - (c + c)) - (kQuarterPi - (head + head)));
    }
    return hx > 0 ? angle : -angle;
}

float Game__Atanf(float x)
{
    static const float kHigh[4] = {4.6364760399e-01f, 7.8539812565e-01f, 9.8279368877e-01f, 1.5707962513e+00f};     // of 0.5, 1, 1.5 and infinity
    static const float kLow[4] = {5.0121582440e-09f, 3.7748947079e-08f, 3.4473217170e-08f, 7.5497894159e-08f};
    static const float A[6] = {3.3333334327e-01f, 1.4285714924e-01f, 9.0908870101e-02f, 6.6610731184e-02f, 4.9768779427e-02f, 1.6285819933e-02f};
    static const float B[5] = {-2.0000000298e-01f, -1.1111110449e-01f, -7.6918758452e-02f, -5.8335702866e-02f, -3.6531571299e-02f};
    const int32_t hx = Bits(x), ix = hx & kAbs;
    if (ix >= 0x50800000) {
        if (ix > kInfinity) return x + x;
        const float limit = kHigh[3] + kLow[3];
        return hx > 0 ? limit : -limit;
    }
    int id = -1;
    if (ix < 0x3ee00000) {
        if (ix < 0x31000000) return x;
    } else {
        x = fabsf(x);
        if (ix < 0x3f300000) { id = 0; x = (x + x - 1.0f) / (x + 2.0f); }
        else if (ix < 0x3f980000) { id = 1; x = (x - 1.0f) / (x + 1.0f); }
        else if (ix < 0x401c0000) { id = 2; x = (x - 1.5f) / Madd(x, 1.5f, 1.0f); }
        else { id = 3; x = -1.0f / x; }
    }
    const float z = x * x, w = z * z, sum = z * Poly(w, A) + w * Poly(w, B);
    if (id < 0) return x - x * sum;
    const float angle = kHigh[id] - (Msub(x, sum, kLow[id]) - x);
    return hx < 0 ? -angle : angle;
}

float Game__Atan2f(float y, float x)
{
    constexpr float kPi = 3.1415925026e+00f, kPiLow = 1.5099578832e-07f, kHalfPiNear = 1.5707963705e+00f, kQuarterPi = 7.8539818525e-01f;
    const int32_t hx = Bits(x), hy = Bits(y), ix = hx & kAbs, iy = hy & kAbs;
    if (ix > kInfinity || iy > kInfinity) return x + y;
    if (hx == kOne) return Game__Atanf(y);
    const bool left = hx < 0, below = hy < 0;
    if (iy == 0) return !left ? y : below ? -kPi : kPi;
    if (ix == 0) return below ? -kHalfPiNear : kHalfPiNear;
    if (ix == kInfinity) {
        const float angle = iy == kInfinity ? (left ? 2.3561944962e+00f : kQuarterPi) : left ? kPi : 0.0f;
        return below ? -angle : angle;
    }
    if (iy == kInfinity) return below ? -kHalfPiNear : kHalfPiNear;
    const int k = (iy - ix) >> 23;
    float z;
    if (k > 60) z = 1.5707964897e+00f;
    else if (left && k < -60) z = 0.0f;
    else z = Game__Atanf(fabsf(y / x));
    if (!left) return below ? -z : z;
    return below ? (z - kPiLow) - kPi : kPi - (z - kPiLow);
}

// ---- Exponent and logarithm ----
float Game__Expf(float x)
{
    static const float P[5] = {1.6666667163e-01f, -2.7777778450e-03f, 6.6137559770e-05f, -1.6533901999e-06f, 4.1381369442e-08f};
    constexpr float kLn2High = 6.9313812256e-01f, kLn2Low = 9.0580006145e-06f;
    const bool negative = Bits(x) < 0;
    const uint32_t hx = Bits(x) & kAbs;
    if (hx >= 0x42b17218) {
        if (hx > (uint32_t)kInfinity) return x + x;
        if (hx == (uint32_t)kInfinity) return negative ? 0.0f : x;
        if (x > 8.8721679688e+01f) return kInf;
        if (x < -1.0397208405e+02f) return 0.0f;
    }
    float high = 0.0f, low = 0.0f;
    int k = 0;
    if (hx > 0x3eb17218) {
        if (hx < 0x3F851592) {
            high = negative ? x + kLn2High : x - kLn2High;
            low = negative ? -kLn2Low : kLn2Low;
            k = negative ? -1 : 1;
        } else {
            k = (int32_t)Madd(x, 1.4426950216e+00f, negative ? -0.5f : 0.5f);
            const float t = (float)k;
            high = x - t * kLn2High;
            low = t * kLn2Low;
        }
        x = high - low;
    } else if (hx < 0x31800000) return x + 1.0f;
    const float t = x * x, c = x - t * Poly(t, P);
    if (k == 0) return 1.0f - (x * c / (c - 2.0f) - x);
    const float y = 1.0f - ((low - x * c / (2.0f - c)) - high);
    if (k >= -125) return FromBits((uint32_t)Bits(y) + ((uint32_t)k << 23));
    return FromBits((uint32_t)Bits(y) + ((uint32_t)(k + 100) << 23)) * 7.8886090522e-31f;
}

float Game__Logf(float x)
{
    static const float A[4] = {6.6666668653e-01f, 2.8571429849e-01f, 1.8183572590e-01f, 1.4798198640e-01f};
    static const float B[3] = {4.0000000596e-01f, 2.2222198546e-01f, 1.5313838422e-01f};
    constexpr float kLn2High = 6.9313812256e-01f, kLn2Low = 9.0580006145e-06f;
    int32_t ix = Bits(x);
    int k = 0;
    if (ix < 0x00800000) {
        if (!(ix & kAbs)) return -kInf;
        if (ix < 0) return kNaN;
        k = -25;
        x *= 33554432.0f;
        ix = Bits(x);
    }
    if (ix >= kInfinity) return x + x;
    k += (ix >> 23) - 127;
    ix &= 0x007fffff;
    const int32_t up = (ix + (0x95f64 << 3)) & 0x800000;
    x = FromBits(ix | (up ^ kOne));
    k += up >> 23;
    const float f = x - 1.0f, dk = (float)k;
    if ((0x007fffff & (15 + ix)) < 16) {                                // close to a power of two
        if (f == 0.0f) return k == 0 ? 0.0f : Madd(dk, kLn2High, dk * kLn2Low);
        const float R = f * f * (0.5f - f * 0.33333333333333333f);
        if (k == 0) return f - R;
        return Msub(dk, kLn2High, (R - dk * kLn2Low) - f);
    }
    const float s = f / (f + 2.0f), z = s * s, w = z * z;
    const float R = Madd(w, Poly(w, B), z * Poly(w, A));
    if (((ix - (0x6147a << 3)) | ((0x6b851 << 3) - ix)) > 0) {
        const float square = f * 0.5f * f;
        if (k == 0) return f - (square - s * (square + R));
        return Msub(dk, kLn2High, (square - Madd(s, square + R, dk * kLn2Low)) - f);
    }
    if (k == 0) return f - s * (f - R);
    return Msub(dk, kLn2High, Msub(s, f - R, dk * kLn2Low) - f);
}

float Game__Log10f(float x)
{
    int32_t hx = Bits(x);
    int k = 0;
    if (hx < 0x00800000) {
        if (!(hx & kAbs)) return -kInf;
        if (hx < 0) return kNaN;
        k = -25;
        x *= 33554432.0f;
        hx = Bits(x);
    }
    if (hx >= kInfinity) return x + x;
    k += (hx >> 23) - 127;
    const int i = k < 0;
    const float y = (float)(k + i);
    x = FromBits((hx & 0x007fffff) | (0x7f - i) << 23);
    return Madd(y, 3.0102920532e-01f, Madd(y, 7.9034151668e-07f, Game__Logf(x) * 4.3429449201e-01f));
}

float Game__Powf(float x, float y)
{
    static const float L[6] = {6.0000002384e-01f, 4.2857143283e-01f, 3.3333334327e-01f, 2.7272811532e-01f, 2.3066075146e-01f, 2.0697501302e-01f};
    static const float P[5] = {1.6666667163e-01f, -2.7777778450e-03f, 6.6137559770e-05f, -1.6533901999e-06f, 4.1381369442e-08f};
    constexpr float kHuge = 1.0e30f, kTiny = 1.0e-30f;
    const int32_t hx = Bits(x), hy = Bits(y), iy = hy & kAbs;
    int32_t ix = hx & kAbs;
    if (iy == 0) return 1.0f;
    if (ix > kInfinity || iy > kInfinity) return x + y;
    int whole = 0;                                                      // for x < 0: 1 when y is an odd number, 2 when it is an even one
    if (hx < 0) {
        if (iy >= 0x4b800000) whole = 2;
        else if (iy >= kOne) {
            const int shift = 23 - ((iy >> 23) - 0x7f);
            const int32_t j = iy >> shift;
            if (j << shift == iy) whole = 2 - (j & 1);
        }
    }
    if (iy == kInfinity) {
        if (ix == kOne) return kNaN;
        if (ix > kOne) return hy >= 0 ? y : 0.0f;
        return hy < 0 ? -y : 0.0f;
    }
    if (iy == kOne) return hy < 0 ? 1.0f / x : x;
    if (hy == 0x40000000) return x * x;
    if (hy == 0x3f000000 && hx >= 0) return sqrtf(x);
    float ax = fabsf(x);
    if (ix == kInfinity || ix == 0 || ix == kOne) {
        float z = hy < 0 ? 1.0f / ax : ax;
        if (hx < 0) {
            if (ix == kOne && whole == 0) z = kNaN;
            else if (whole == 1) z = -z;
        }
        return z;
    }
    if (hx < 0 && whole == 0) return kNaN;

    float t1, t2;                                                       // log2(|x|) = t1 + t2
    if (iy > 0x4d000000) {
        if (ix < 0x3f7ffff8) return hy < 0 ? kInf : 0.0f;
        if (ix > 0x3f800007) return hy > 0 ? kInf : 0.0f;
        const float t = x - 1.0f;
        const float w = t * t * (0.5f - t * (0.333333333333f - t * 0.25f));
        const float u = t * 1.4426879883e+00f, v = Msub(t, 7.0526075433e-06f, w * 1.4426950216e+00f);
        t1 = Head(u + v);
        t2 = v - (t1 - u);
    } else {
        int n = 0;
        if (ix < 0x00800000) {
            ax *= 16777216.0f;
            n = -24;
            ix = Bits(ax);
        }
        n += (ix >> 23) - 0x7f;
        const int32_t j = ix & 0x007fffff;
        ix = j | kOne;
        int k = 0;                                                      // the logarithm is taken from 1 (k = 0) or 1.5 (k = 1)
        if (j > 0x1cc471) {
            if (j < 0x5db3d7) k = 1;
            else { n++; ix -= 0x00800000; }
        }
        ax = FromBits(ix);
        const float base = k ? 1.5f : 1.0f, dpHigh = k ? 5.84960938e-01f : 0.0f, dpLow = k ? 1.56322085e-06f : 0.0f;
        const float v = 1.0f / (ax + base), u = ax - base, s = u * v, sHigh = Head(s);
        const float tHigh = FromBits(((ix >> 1) | 0x20000000) + 0x0040000 + (k << 21)), tLow = ax - (tHigh - base);
        const float sLow = v * ((u - sHigh * tHigh) - sHigh * tLow);
        const float s2 = s * s, r = Madd(s2 * s2, Poly(s2, L), sLow * (sHigh + s));
        const float square = sHigh * sHigh, a = Head(square + 3.0f + r), b = r - ((a - 3.0f) - square);
        const float c = sHigh * a, d = Madd(sLow, a, b * s), pHigh = Head(c + d), pLow = d - (pHigh - c);
        const float zHigh = pHigh * 9.6179199219e-01f, zLow = Madd(pHigh, 4.7017383622e-06f, pLow * 9.6179670095e-01f) + dpLow, t = (float)n;
        t1 = Head(zHigh + zLow + dpHigh + t);
        t2 = zLow - (((t1 - t) - dpHigh) - zHigh);
    }

    const float sign = hx < 0 && whole == 1 ? -1.0f : 1.0f;
    const float yHigh = Head(y), pLow = Madd(y - yHigh, t1, y * t2);
    float pHigh = yHigh * t1, z = pLow + pHigh;
    const int32_t j = Bits(z);
    if (j > 0x43000000) return sign * kHuge * kHuge;
    if (j == 0x43000000) {
        if (pLow + 4.2995665694e-08f > z - pHigh) return sign * kHuge * kHuge;
    } else if ((j & kAbs) > 0x43160000) return sign * kTiny * kTiny;
    else if (j == (int32_t)0xc3160000 && pLow <= z - pHigh) return sign * kTiny * kTiny;

    int n = 0;                                                          // 2 to the power of n + z, z between -0.5 and 0.5
    if ((j & kAbs) > 0x3f000000) {
        int32_t bits = j + (0x00800000 >> (((j & kAbs) >> 23) - 0x7f + 1));
        const int k = ((bits & kAbs) >> 23) - 0x7f;
        const float t = FromBits(bits & ~(0x007fffff >> k));
        n = ((bits & 0x007fffff) | 0x00800000) >> (23 - k);
        if (j < 0) n = -n;
        pHigh -= t;
    }
    const float t = Head(pLow + pHigh);
    const float u = t * 6.93145752e-01f, v = Madd(pLow - (t - pHigh), 6.9314718246e-01f, t * 1.42860654e-06f);
    z = u + v;
    const float w = v - (z - u), square = z * z, c = z - square * Poly(square, P);
    const float r = z * c / (c - 2.0f) - Madd(z, w, w);
    z = 1.0f - (r - z);
    const uint32_t bits = (uint32_t)Bits(z) + ((uint32_t)n << 23);
    return sign * ((int32_t)bits >> 23 <= 0 ? Scalbn(z, n) : FromBits(bits));
}

// ---- Whole numbers ----
float Game__Fmodf(float x, float y)
{
    const uint32_t sign = Bits(x) & 0x80000000;
    int32_t hx = Bits(x) & kAbs, hy = Bits(y) & kAbs;
    if (hy == 0 || hx >= kInfinity || hy > kInfinity) return kNaN;
    if (hx < hy) return x;
    auto split = [](int32_t bits, int& exponent) {                      // the fraction with its leading 1
        exponent = bits >> 23;
        if (exponent) return (bits & 0x007fffff) | 0x00800000;
        for (exponent = 1; bits < 0x00800000; exponent--) bits <<= 1;
        return bits;
    };
    int ex, ey;
    hx = split(hx, ex);
    hy = split(hy, ey);
    for (; ex > ey; ex--) {
        if (hx >= hy) hx -= hy;
        hx <<= 1;
    }
    if (hx >= hy) hx -= hy;
    if (hx == 0) return FromBits(sign);
    for (; hx < 0x00800000; ey--) hx <<= 1;
    return FromBits(sign | (ey > 0 ? (hx & 0x007fffff) | ey << 23 : hx >> (1 - ey)));
}

float Game__Floorf(float x)
{
    int32_t bits = Bits(x);
    const int exponent = ((bits >> 23) & 0xFF) - 0x7F;
    if (exponent >= 23) return x;
    if (exponent < 0) return bits >= 0 ? 0.0f : bits & kAbs ? -1.0f : x;
    const int32_t fraction = 0x007FFFFF >> exponent;
    if (!(bits & fraction)) return x;
    if (bits < 0) bits += 0x00800000 >> exponent;
    return FromBits(bits & ~fraction);
}

float Game__Ceilf(float x)
{
    int32_t bits = Bits(x);
    const int exponent = ((bits >> 23) & 0xFF) - 0x7F;
    if (exponent >= 23) return x;
    if (exponent < 0) return bits < 0 ? -0.0f : bits ? 1.0f : x;
    const int32_t fraction = 0x007FFFFF >> exponent;
    if (!(bits & fraction)) return x;
    if (bits > 0) bits += 0x00800000 >> exponent;
    return FromBits(bits & ~fraction);
}
}
