// reference_libc MAIN.DOL ENV [NAME | --sums]: calls the console's C library in the translated program and in this port with the same arguments
// and compares every result. NAME: only this function ("text" for everything that is not maths). --sums: prints tests/libc/sums.txt instead.
// Built and run by reference.sh. Exit code 0: no difference, or only the one named below.
//
// The translated program divides wrongly by zero in one case: NaN / 0 is infinite there, on the console it is NaN. So logf and log10f of a negative
// NaN differ; these calls count as explained.
#include "boot.h"
#include "sums.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <unistd.h>

extern void install_aot(Cpu&);
namespace {
constexpr u32 kText = 0x80700000, kText2 = 0x80700800, kFormat = 0x80701000, kOut = 0x80702000;     // free memory of the console
constexpr u32 kSprintf = 0x8018E650, kSscanf = 0x8018E730, kAtof = 0x8018F6F8, kAtoi = 0x8018F71C, kQsort = 0x8018FAE0, kStrcasecmp = 0x80190C20, kStrncasecmp = 0x80190EDC,
    kStrlwr = 0x8030C6CC, kRand = 0x8030C594;
Game g;

void Write(u32 at, const std::string& s) { for (size_t i = 0; i <= s.size(); i++) g.mem.wr8(at + i, i < s.size() ? s[i] : 0); }
std::string Read(u32 at) { std::string s; while (char c = (char)g.mem.rd8(at++)) s += c; return s; }
u32 Call(u32 address, std::initializer_list<u32> ints, std::initializer_list<double> floats = {}, double* result = nullptr)
{
    u32 r3 = 0;
    double f1 = 0;
    g.cpu.call_cr1 = floats.size() != 0;
    g.cpu.call_with(address, ints.begin(), (int)ints.size(), floats.begin(), (int)floats.size(), &r3, &f1);
    if (result) *result = f1;
    return r3;
}
struct Count {
    const char* name;
    long all = 0, bad = 0, explained = 0;
    void Report() const { printf("%-12s %9ld calls, %ld different, %ld explained\n", name, all, bad, explained); }
    void Text(const std::string& what, const std::string& theirs, const std::string& ours)
    {
        all++;
        if (theirs == ours) return;
        if (bad++ < 5) printf("%s %s: console \"%s\", port \"%s\"\n", name, what.c_str(), theirs.c_str(), ours.c_str());
    }
};

long CompareMath(const MathCase& c, int count)
{
    Count n{c.name};
    Rng r{1};
    for (int i = 0; i < count; i++) {
        const float x = r.Any(), y = c.two ? r.Any() : 0.0f;
        double f1;
        if (c.two) Call(c.address, {}, {x, y}, &f1);
        else Call(c.address, {}, {x}, &f1);
        const float theirs = (float)f1, ours = c.two ? c.two(x, y) : c.one(x);
        n.all++;
        if (std::bit_cast<u32>(theirs) == std::bit_cast<u32>(ours) || (std::isnan(theirs) && std::isnan(ours))) continue;
        if (std::isnan(x) && std::isnan(ours) && std::isinf(theirs)) { n.explained++; continue; }
        if (n.bad++ < 5) printf("%s(%a, %a): console %a (%08x), port %a (%08x)\n", c.name, x, y, theirs, std::bit_cast<u32>(theirs), ours, std::bit_cast<u32>(ours));
    }
    n.Report();
    return n.bad;
}

long CompareText()
{
    Count print{"sprintf"}, scan{"sscanf"}, number{"atof"}, integer{"atoi"}, compare{"strcasecmp"}, lower{"strlwr"}, sort{"qsort"}, random{"rand"};
    Rng r{2};                                           // the same order of arguments as in sums.h
    char text[1024];
    for (const PrintCase& c : kPrint) {
        Write(kFormat, c.format);
        for (int i = 0; i < kTextCount; i++) {
            const PrintArgs a = RandomPrintArgs(r);
            Write(kText, a.s);
            u32 length;
            switch (c.kind) {
            case PrintCase::kDouble: length = Call(kSprintf, {kOut, kFormat}, {a.d}); break;
            case PrintCase::kInt: length = Call(kSprintf, {kOut, kFormat, (u32)a.i}); break;
            case PrintCase::kText: length = Call(kSprintf, {kOut, kFormat, kText}); break;
            case PrintCase::kText2: length = Call(kSprintf, {kOut, kFormat, kText, kText}); break;
            case PrintCase::kTwoInts: length = Call(kSprintf, {kOut, kFormat, (u32)a.j, (u32)a.i}); break;
            default: length = Call(kSprintf, {kOut, kFormat, kText, (u32)a.i}, {a.d}); break;
            }
            const int ours = CallPrint(text, c, a);
            char what[128];
            snprintf(what, sizeof what, "%s of %.17g, %d, %d, '%s'", c.format, a.d, a.i, a.j, a.s.c_str());
            print.Text(what, Read(kOut) + "/" + std::to_string((int)length), std::string(text) + "/" + std::to_string(ours));
        }
    }
    for (const ScanCase& c : kScan) {
        Write(kFormat, c.format);
        for (int i = 0; i < kTextCount; i++) {
            const std::string s = RandomScanText(r, c);
            Write(kText, s);
            uint32_t out[3] = {};
            for (int k = 0; k < 3; k++) g.mem.wr32(kOut + 4 * k, 0);
            const int theirs = (int)Call(kSscanf, {kText, kFormat, kOut, kOut + 4, kOut + 8}), ours = Game__Sscanf(s.c_str(), c.format, &out[0], &out[1], &out[2]);
            char a[96], b[96];
            snprintf(a, sizeof a, "%d: %08x %08x %08x", theirs, g.mem.rd32(kOut), g.mem.rd32(kOut + 4), g.mem.rd32(kOut + 8));
            snprintf(b, sizeof b, "%d: %08x %08x %08x", ours, out[0], out[1], out[2]);
            scan.Text("'" + s + "' as '" + c.format + "'", a, b);
        }
    }
    for (int i = 0; i < 10 * kTextCount; i++) {
        std::string s = RandomNumber(r);
        Write(kText, s);
        double f1;
        Call(kAtof, {kText}, {}, &f1);
        char a[64], b[64];
        snprintf(a, sizeof a, "%a", f1);
        snprintf(b, sizeof b, "%a", Game__Atof(s.c_str()));
        number.Text(s, a, b);
        s = RandomInteger(r);
        Write(kText, s);
        integer.Text(s, std::to_string((int)Call(kAtoi, {kText})), std::to_string(Game__Atoi(s.c_str())));
        const std::string one = RandomName(r), two = RandomName(r);
        const int n = r.Below(5);
        Write(kText, one);
        Write(kText2, two);
        compare.Text(one + "|" + two, std::to_string((int)Call(kStrcasecmp, {kText, kText2})), std::to_string(Game__Strcasecmp(one.c_str(), two.c_str())));
        compare.Text(one + "|" + two + "|" + std::to_string(n), std::to_string((int)Call(kStrncasecmp, {kText, kText2, (u32)n})),
            std::to_string(Game__Strncasecmp(one.c_str(), two.c_str(), n)));
        Call(kStrlwr, {kText});
        snprintf(text, sizeof text, "%s", one.c_str());
        Game__Strlwr(text);
        lower.Text(one, Read(kText), text);
    }
    for (int i = 0; i < kTextCount / 10; i++) {
        std::vector<char> items = RandomItems(r);
        for (size_t k = 0; k < items.size(); k++) g.mem.wr8(kOut + k, items[k]);
        Call(kQsort, {kOut, (u32)items.size() / 4, 4, kStrcasecmp});
        Game__Qsort(items.data(), items.size() / 4, 4, CompareItems);
        std::string theirs, ours;
        for (size_t k = 0; k < items.size(); k++) { theirs += (char)(g.mem.rd8(kOut + k) | 0x20); ours += (char)(items[k] | 0x20); }
        for (size_t k = 0; k < items.size(); k++) { theirs += (char)g.mem.rd8(kOut + k); ours += items[k]; }
        sort.Text(std::to_string(items.size() / 4) + " items", theirs, ours);
    }
    for (int i = 0; i < kTextCount; i++) random.Text(std::to_string(i), std::to_string(Call(kRand, {})), std::to_string(Game__Rand()));
    long bad = 0;
    for (const Count* c : {&print, &scan, &number, &integer, &compare, &lower, &sort, &random}) { c->Report(); bad += c->bad; }
    return bad;
}
}

int main(int argc, char** argv)
{
    if (argc < 3) { fprintf(stderr, "usage: reference_libc MAIN.DOL ENV [NAME | --sums]\n"); return 2; }
    const std::string only = argc > 3 ? argv[3] : "";
    if (only == "--sums") {
        printf("# Sums over the results of the console's C library, made by tests/libc/reference.sh: NAME/CALLS SUM\n");
        auto print = [](const std::string& name, const Sum& sum) { printf("%s %016llx\n", name.c_str(), (unsigned long long)sum.value); };
        ForEachSum(kShortCount, print);
        ForEachSum(kLongCount, [&](const std::string& name, const Sum& sum) { if (name.find('/') != std::string::npos) print(name, sum); });
        return 0;
    }
    setvbuf(stdout, nullptr, _IOLBF, 0);
    g.native_gx = g.native_ax = true;
    g.init(argv[1], argv[2], "");
    install_aot(g.cpu);
    g.cpu.link_aot();
    g.cpu.r[13] = g.cpu.r[2] = 0x8040CCE0;
    long bad = 0;
    for (const MathCase& c : kMath) if (only.empty() || only == c.name) bad += CompareMath(c, kLongCount);
    if (only.empty() || only == "text") bad += CompareText();
    fflush(stdout);
    _exit(bad != 0);
}
