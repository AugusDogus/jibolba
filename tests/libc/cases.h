#pragma once
// The arguments with which the console's C library is tested: the same in libc_test (this port alone, against recorded sums) and in reference_libc
// (this port against the translated program, call by call).
#include "clib/game_libc.h"
#include <bit>
#include <cmath>
#include <stdint.h>
#include <string>
#include <vector>

struct Rng {
    uint64_t state;
    uint64_t Next() { uint64_t z = (state += 0x9E3779B97F4A7C15); z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9; z = (z ^ z >> 27) * 0x94D049BB133111EB; return z ^ z >> 31; }
    int Below(int n) { return (int)(Next() % n); }
    float Range(float s) { return (float)((double)(int64_t)Next() * (s / 9223372036854775808.0)); }
    // Half of them of the sizes that the game uses, the others any 32 bits: huge, tiny, subnormal, infinite, not a number.
    float Any()
    {
        const uint64_t kind = Next() >> 61;
        if (kind == 0) return Range(1.0f);
        if (kind == 1) return Range(10.0f);
        if (kind == 2) return Range(1000.0f);
        if (kind == 3) return (float)(Below(41) - 20) * 0.5f;
        return std::bit_cast<float>((uint32_t)Next());
    }
};

struct Sum {        // FNV-1a over 32-bit words; every NaN counts as the same
    uint64_t value = 14695981039346656037u;
    void Add(uint32_t word) { value = (value ^ word) * 1099511628211u; }
    void Add(float x) { Add(std::isnan(x) ? 0x7FC00000u : std::bit_cast<uint32_t>(x)); }
    void Add(const std::string& s) { for (unsigned char c : s) Add((uint32_t)c); Add(0x100u); }
};

// ---- Maths ----
struct MathCase { const char* name; float (*one)(float); float (*two)(float, float); uint32_t address; };       // address: in the console's program
inline const MathCase kMath[] = {
    {"sinf", Game__Sinf, nullptr, 0x8018D424}, {"cosf", Game__Cosf, nullptr, 0x8018D25C}, {"tanf", Game__Tanf, nullptr, 0x8018D500},
    {"asinf", Game__Asinf, nullptr, 0x8018C020}, {"acosf", Game__Acosf, nullptr, 0x8018BDD4}, {"atanf", Game__Atanf, nullptr, 0x8018D04C},
    {"atan2f", nullptr, Game__Atan2f, 0x8018C24C}, {"expf", Game__Expf, nullptr, 0x8018C46C}, {"logf", Game__Logf, nullptr, 0x8030BA8C},
    {"log10f", Game__Log10f, nullptr, 0x8030BD0C}, {"powf", nullptr, Game__Powf, 0x8018C860}, {"fmodf", nullptr, Game__Fmodf, 0x8018C698},
    {"floorf", Game__Floorf, nullptr, 0x8018D35C}, {"ceilf", Game__Ceilf, nullptr, 0x8030BE18},
    {"sqrtf", [](float x) { return sqrtf(x); }, nullptr, 0x8018CF54},
};

// ---- Text ----
struct PrintCase {
    const char* format;
    enum { kDouble, kInt, kText, kText2, kTwoInts, kTextIntDouble } kind;
};
inline const PrintCase kPrint[] = {
    {"%f", PrintCase::kDouble}, {"%g", PrintCase::kDouble}, {"%5g", PrintCase::kDouble}, {"%.0f", PrintCase::kDouble}, {"%.1f", PrintCase::kDouble},
    {"%.2f", PrintCase::kDouble}, {"%.3f", PrintCase::kDouble}, {"%.4f", PrintCase::kDouble}, {"%3.0f", PrintCase::kDouble}, {"%4.4f", PrintCase::kDouble},
    {"%08.3f", PrintCase::kDouble}, {"%-12.2f|", PrintCase::kDouble}, {"%+.3f", PrintCase::kDouble}, {"%e", PrintCase::kDouble}, {"%.3g", PrintCase::kDouble},
    {"%#g", PrintCase::kDouble}, {"%G", PrintCase::kDouble}, {"%.10E", PrintCase::kDouble},
    {"%d", PrintCase::kInt}, {"%i", PrintCase::kInt}, {"%5d", PrintCase::kInt}, {"%-5d|", PrintCase::kInt}, {"%02d", PrintCase::kInt}, {"%04d", PrintCase::kInt},
    {"%.3d", PrintCase::kInt}, {"%+d", PrintCase::kInt}, {"% d", PrintCase::kInt}, {"%8.5d", PrintCase::kInt}, {"%ld", PrintCase::kInt}, {"%8ld", PrintCase::kInt},
    {"%u", PrintCase::kInt}, {"%x", PrintCase::kInt}, {"%08x", PrintCase::kInt}, {"%08X", PrintCase::kInt}, {"%lx", PrintCase::kInt}, {"%#x", PrintCase::kInt},
    {"%o", PrintCase::kInt}, {"%#o", PrintCase::kInt}, {"%hd", PrintCase::kInt}, {"%hu", PrintCase::kInt}, {"100%% %k %d%%", PrintCase::kInt},
    {"%s", PrintCase::kText}, {"%25s", PrintCase::kText}, {"%-10s|", PrintCase::kText}, {"%.3s", PrintCase::kText}, {"%8.2s|", PrintCase::kText},
    {"%1.1s\\%s", PrintCase::kText2}, {"%*d", PrintCase::kTwoInts}, {"%-*d|", PrintCase::kTwoInts}, {"%.*d", PrintCase::kTwoInts}, {"%d:%02d", PrintCase::kTwoInts},
    {"%s = %d (%f)", PrintCase::kTextIntDouble},
};
struct PrintArgs { double d; int i, j; std::string s; };

inline std::string RandomName(Rng& r)
{
    static const char kLetters[] = "aAbBzZ_19 .@[`{";
    std::string s;
    for (int n = r.Below(7); n > 0; n--) s += kLetters[r.Below(sizeof(kLetters) - 1)];
    return s;
}
inline PrintArgs RandomPrintArgs(Rng& r)
{
    PrintArgs a;
    a.d = r.Any();
    if (r.Below(4) == 0) a.d = r.Below(2001) * 0.005 - 5.0;            // halves of the last digit
    if (!std::isfinite(a.d)) a.d = 0.0;
    a.i = r.Below(3) ? r.Below(2001) - 1000 : (int)r.Next();
    a.j = r.Below(25) - 12;
    a.s = RandomName(r);
    return a;
}

inline std::string RandomNumber(Rng& r)
{
    static const char* const kStart[] = {"", "", "", " ", "\t\n", "-", "-", "+", " -"};
    std::string s = kStart[r.Below(9)];
    auto digits = [&](int most) { for (int n = r.Below(most + 1); n > 0; n--) s += (char)('0' + r.Below(10)); };
    digits(r.Below(8) ? 4 : 20);
    if (r.Below(4)) { s += '.'; digits(r.Below(8) ? 6 : 20); }
    if (r.Below(8) == 0) { s += r.Below(2) ? 'e' : 'E'; if (r.Below(2)) s += r.Below(3) ? '-' : '+'; digits(2); }
    if (r.Below(8) == 0) s += RandomName(r);
    return s;
}
inline std::string RandomInteger(Rng& r)
{
    std::string s = r.Below(3) ? "" : r.Below(2) ? " -" : "+";
    for (int n = r.Below(r.Below(4) ? 6 : 13); n > 0; n--) s += (char)('0' + r.Below(10));
    if (r.Below(4) == 0) s += RandomName(r);
    return s;
}

struct ScanCase { const char* format; bool integers; const char* before; const char* between; const char* after; };
inline const ScanCase kScan[] = {
    {"%f", false, "", " ", ""}, {" [ %f %f %f ] ", false, "[", " ", "]"}, {" %f %f %f ", false, " ", " ", " "}, {"%f,%f,%f", false, "", ",", ""}, {"%5f%f", false, "", "", ""},
    {"%d", true, "", " ", ""}, {"%u", true, "", " ", ""}, {"%x", true, "0x", " ", ""}, {"%d %d %d", true, "", " ", ""}, {"%d%%%d", true, "", "%", ""}, {"%3d%*d%d", true, "", " ", ""},
};
inline std::string RandomScanText(Rng& r, const ScanCase& c)
{
    std::string s = r.Below(8) ? c.before : "";
    for (int i = 0; i < 3; i++) { if (i) s += c.between; s += c.integers ? RandomInteger(r) : RandomNumber(r); }
    if (r.Below(8)) s += c.after;
    return s;
}

// Elements of four bytes for qsort, compared without case, so that equal ones can be told apart
inline std::vector<char> RandomItems(Rng& r)
{
    static const char kLetters[] = "abAB";
    std::vector<char> items(4 * r.Below(120));
    for (size_t i = 0; i < items.size(); i++) items[i] = i % 4 < 2 ? kLetters[r.Below(4)] : 0;
    return items;
}
