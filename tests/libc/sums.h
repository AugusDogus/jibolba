#pragma once
// The sums over the results of this port, for the list tests/libc/sums.txt. A name ends in the number of calls.
#include "cases.h"

constexpr int kShortCount = 200000, kLongCount = 5000000, kTextCount = 20000;

inline float CallMath(const MathCase& c, Rng& r)
{
    const float x = r.Any(), y = c.two ? r.Any() : 0.0f;
    return c.two ? c.two(x, y) : c.one(x);
}
inline int CallPrint(char* to, const PrintCase& c, const PrintArgs& a)
{
    switch (c.kind) {
    case PrintCase::kDouble: return Game__Sprintf(to, c.format, a.d);
    case PrintCase::kInt: return Game__Sprintf(to, c.format, a.i);
    case PrintCase::kText: return Game__Sprintf(to, c.format, a.s.c_str());
    case PrintCase::kText2: return Game__Sprintf(to, c.format, a.s.c_str(), a.s.c_str());
    case PrintCase::kTwoInts: return Game__Sprintf(to, c.format, a.j, a.i);
    default: return Game__Sprintf(to, c.format, a.s.c_str(), a.i, a.d);
    }
}
inline int CompareItems(const void* a, const void* b) { return Game__Strcasecmp((const char*)a, (const char*)b); }

template <class F> void ForEachSum(int count, F&& give)
{
    for (const MathCase& c : kMath) {
        Rng r{1};
        Sum sum;
        for (int i = 0; i < count; i++) sum.Add(CallMath(c, r));
        give(std::string(c.name) + "/" + std::to_string(count), sum);
    }
    Sum print, scan, atofSum, atoiSum, compare, sort;
    Rng r{2};
    char text[1024];
    for (const PrintCase& c : kPrint)
        for (int i = 0; i < kTextCount; i++) { print.Add((uint32_t)CallPrint(text, c, RandomPrintArgs(r))); print.Add(std::string(text)); }
    for (const ScanCase& c : kScan)
        for (int i = 0; i < kTextCount; i++) {
            uint32_t out[3] = {};
            scan.Add((uint32_t)Game__Sscanf(RandomScanText(r, c).c_str(), c.format, &out[0], &out[1], &out[2]));
            for (uint32_t word : out) scan.Add(word == 0xFFC00000 ? 0x7FC00000 : word);     // 0 * infinity has a sign on x86 and none on ARM and the console
        }
    for (int i = 0; i < 10 * kTextCount; i++) {
        atofSum.Add((float)Game__Atof(RandomNumber(r).c_str()));
        atoiSum.Add((uint32_t)Game__Atoi(RandomInteger(r).c_str()));
        const std::string a = RandomName(r), b = RandomName(r);
        const int n = r.Below(5);
        compare.Add((uint32_t)Game__Strcasecmp(a.c_str(), b.c_str()));
        compare.Add((uint32_t)Game__Strncasecmp(a.c_str(), b.c_str(), n));
    }
    for (int i = 0; i < kTextCount / 10; i++) {
        std::vector<char> items = RandomItems(r);
        Game__Qsort(items.data(), items.size() / 4, 4, CompareItems);
        sort.Add(std::string(items.begin(), items.end()));
    }
    give("sprintf", print); give("sscanf", scan); give("atof", atofSum); give("atoi", atoiSum); give("strcasecmp", compare); give("qsort", sort);
}
