// libc_test SUMS [COUNT]: the console's maths, printing, reading and sorting as this program does them, against the sums in SUMS (tests/libc/sums.txt).
// The sums were made by reference_libc, after every single result had been compared with the translated program. So this test needs nothing
// of the game and can run on every system. COUNT: calls of each maths function, 200000 (the default) or 5000000. Exit code 0: all equal.
#include "cases.h"
#include "sums.h"
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
// What the console's fctiwz does, from its description and without floating point: towards zero, limits at both ends, NaN is the smallest number.
S32 Fctiwz(double value)
{
    const uint64_t bits = std::bit_cast<uint64_t>(value);
    const bool negative = bits >> 63;
    const int exponent = (int)(bits >> 52 & 0x7FF) - 1023;
    const uint64_t fraction = bits & 0xFFFFFFFFFFFFF;
    if (exponent == 1024 && fraction) return INT32_MIN;
    if (exponent < 0) return 0;
    if (exponent > 31) return negative ? INT32_MIN : INT32_MAX;
    const uint64_t whole = (fraction | 1ull << 52) >> (52 - exponent);
    if (negative) return whole >= 0x80000000u ? INT32_MIN : -(S32)whole;
    return whole > 0x7FFFFFFF ? INT32_MAX : (S32)whole;
}
// GCC's code for a float as an unsigned number: below 2^31 as it is, otherwise 2^31 less and the high bit flipped.
U32 Fixuns(double value)
{
    if (value >= 2147483648.0) return (U32)Fctiwz(value - 2147483648.0) ^ 0x80000000;
    return (U32)Fctiwz(value);
}
int TestSizes()
{
    int bad = 0;
    for (int size = 0; size < 12; size++) {
        char text[16] = "###############";
        const int length = Game__Snprintf(text, size, "%s %.2f", "abc", 1.25);
        const std::string want = size ? std::string("abc 1.25").substr(0, size - 1) : "";
        if (length == 8 && (size ? want == text : text[0] == '#') && text[size > 8 ? 9 : size] == '#') continue;
        bad++;
        printf("snprintf with %d bytes: \"%.15s\", length %d\n", size, text, length);
    }
    return bad;
}
int TestConversions()
{
    int bad = 0;
    auto check = [&](double x) {
        if (ToS32(x) == Fctiwz(x) && ToU32(x) == Fixuns(x)) return;
        if (bad++ < 5) printf("ToS32(%g) is %d, should be %d; ToU32 is %u, should be %u\n", x, ToS32(x), Fctiwz(x), ToU32(x), Fixuns(x));
    };
    for (uint64_t i = 0; i < 0x100000000; i += 251) check(std::bit_cast<float>((uint32_t)i));
    for (double edge : {0.0, 1.0, 2147483647.0, 2147483648.0, 2147483649.0, 4294967295.0, 4294967296.0})
        for (double step : {-1.0, -0.5, -0.001, 0.0, 0.001, 0.5, 1.0}) { check(edge + step); check(-edge - step); }
    return bad;
}
}

int main(int argc, char** argv)
{
    if (argc < 2) { fprintf(stderr, "usage: libc_test SUMS [COUNT]\n"); return 2; }
    const int count = argc > 2 ? atoi(argv[2]) : kShortCount;
    std::map<std::string, std::string> known;
    FILE* file = fopen(argv[1], "r");
    if (!file) { fprintf(stderr, "libc_test: cannot open %s\n", argv[1]); return 2; }
    char line[256], name[64], sum[64];
    while (fgets(line, sizeof line, file)) if (sscanf(line, "%63s %63s", name, sum) == 2 && name[0] != '#') known[name] = sum;
    fclose(file);

    int bad = 0, all = 0;
    ForEachSum(count, [&](const std::string& what, const Sum& got) {
        char text[32];
        snprintf(text, sizeof text, "%016llx", (unsigned long long)got.value);
        all++;
        if (known.count(what) && known[what] == text) return;
        bad++;
        printf("%s: sum %s, should be %s\n", what.c_str(), text, known.count(what) ? known[what].c_str() : "in the list, but is not");
    });
    const int conversions = TestConversions() + TestSizes();
    printf("console's C library: %d of %d sums equal, %d other faults, %d calls of each maths function\n", all - bad, all, conversions, count);
    return bad || conversions;
}
