// Calls single functions of the game with made-up input, once as they are compiled here and once in the console's program, and compares the results.
//   function_run MAIN.DOL SYMBOLS.TXT [options]
// Options:
//   --times N       inputs for each written test (default 1000); a tenth of it for those with made-up arguments (ANY)
//   --jobs N        tests at the same time (default 6)
//   --seconds N     the most that one test may take (default 60)
//   --only TEXT     only the test with this name, or if there is none, those with this text in their name
//   --input N       only this input, with everything that goes in and comes out
//   --known FILE    functions that are known to differ (known.txt); a function that is bad and not in it is an error
//   --level IMAGE LEVEL MEMORY    the tests that need a level: IMAGE is the disc, MEMORY the reference's image loaded_LEVEL.mem (reference/README.md)
//   --zeros         many floats of the input are 0 or equal to each other, for divisions by 0 and comparisons with what is not a number
//   --spoil         a test of the comparison: one value of this side is changed after each call. Prints how many of the calls were bad, all should be
//   --all           a line for each function, not only for those with something to say
// Exit code 0: no function gave a result that rounding does not explain, except for the known ones.
#include "case.h"
#include "probe/unit_order.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {
struct Options { const char* dol = 0; const char* symbols = 0; int times = 1000, jobs = 6, seconds = 60; const char* only = 0; long input = -1; const char* known = 0; bool all = false; const char *image = 0, *level = 0, *memory = 0; };
struct Running { pid_t process; FunctionTest* test; FILE* out; };

[[noreturn]] void Usage(const char* why)
{
    fprintf(stderr, "function_run: %s\nusage: function_run MAIN.DOL SYMBOLS.TXT [--times N] [--jobs N] [--seconds N] [--only TEXT] [--input N] [--known FILE] [--level IMAGE LEVEL MEMORY] [--zeros] [--spoil] [--all]\n", why);
    exit(2);
}
Options Parse(int argc, char** argv)
{
    Options o;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&] { if (++i == argc) Usage(("a value is missing behind " + a).c_str()); return argv[i]; };
        if (a == "--times") o.times = atoi(next());
        else if (a == "--jobs") o.jobs = std::max(1, atoi(next()));
        else if (a == "--seconds") o.seconds = std::max(1, atoi(next()));
        else if (a == "--only") o.only = next();
        else if (a == "--input") o.input = atol(next());
        else if (a == "--known") o.known = next();
        else if (a == "--all") o.all = true;
        else if (a == "--zeros") Case::sZeros = true;
        else if (a == "--spoil") Case::sSpoil = true;
        else if (a == "--level") { o.image = next(); o.level = next(); o.memory = next(); }
        else if (a[0] == '-') Usage(("unknown option " + a).c_str());
        else if (!o.dol) o.dol = argv[i];
        else if (!o.symbols) o.symbols = argv[i];
        else Usage(("one argument too many: " + a).c_str());
    }
    if (!o.symbols) Usage("build/G2FE78/main.dol and config/G2FE78/symbols.txt are needed");
    return o;
}

FILE* sOut;
void WriteStats()
{
    for (auto& [name, s] : Case::sStats) fprintf(sOut, "F\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%g\t%s\n", name.c_str(), s.calls, s.spoiled, s.equal, s.close, s.rounding, s.bad, s.worst, s.example.c_str());
    fflush(sOut);
}
void OnCrash(int signal)
{
    FunctionStats& s = Case::sStats[Case::sRunning];
    s.bad++;
    if (s.example.empty()) s.example = std::string(signal == SIGALRM ? "no end in time" : "the function crashed here") + ", input " + std::to_string(Case::sRunningNumber);
    WriteStats();
    fflush(stdout);
    _exit(1);
}
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
extern "C" void __sanitizer_set_death_callback(void (*)(void));
void OnReport() { OnCrash(SIGSEGV); }
#endif
#endif

void Child(FunctionTest* test, const Options& o, FILE* out)
{
    sOut = out;
#if __has_feature(address_sanitizer)
    __sanitizer_set_death_callback(OnReport);
#else
    for (int s : { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT }) signal(s, OnCrash);
#endif
    signal(SIGALRM, OnCrash);
    alarm(o.seconds);
    if (o.input >= 0) { Case t(test->name, (unsigned)o.input, true); test->run(t); }
    else for (int i = 0; i < (test->any ? (o.times + 9) / 10 : o.times); i++) { Case t(test->name, i, false); test->run(t); }
    WriteStats();
    if (Case::sSearches) printf("%s: %d of %d searches found something\n", test->name, Case::sFound, Case::sSearches);
    fflush(stdout);
    _exit(Case::sSearches && !Case::sFound && o.input < 0);
}
}

bool LoadLevel(const char* image, const char* level);     // load_level.cpp

int main(int argc, char** argv)
{
    UnitOrder__Check();
    Options o = Parse(argc, argv);
    if (!Console::Open(o.dol, o.symbols)) return 1;
    if (o.level && !(LoadLevel(o.image, o.level) && Console::LoadMemory(o.memory))) { fflush(stdout); _exit(1); }
    std::set<std::string> known;
    if (o.known) {
        FILE* f = fopen(o.known, "r");
        char line[512], name[256];
        while (f && fgets(line, sizeof line, f)) if (line[0] != '#' && sscanf(line, "%255s", name) == 1) known.insert(name);
        if (!f) { fprintf(stderr, "The list of known differences %s cannot be read.\n", o.known); return 1; }
        fclose(f);
    }
    std::vector<FunctionTest*> tests;
    for (FunctionTest* t = FunctionTest::sFirst; t; t = t->next) if (t->level == !!o.level && (!o.only || strstr(t->name, o.only))) tests.push_back(t);
    std::sort(tests.begin(), tests.end(), [](FunctionTest* a, FunctionTest* b) { return strcmp(a->name, b->name) < 0; });
    for (FunctionTest* t : tests) if (o.only && !strcmp(t->name, o.only)) { tests = { t }; break; }
    if (tests.empty()) Usage("no test has that name");

    // Each test runs in a process of its own: a crash is a result like any other, and the variables of the game are as at the start.
    std::map<std::string, FunctionStats> stats;
    std::vector<Running> running;
    bool broken = false;
    size_t next = 0;
    auto finish = [&](Running& r) {
        int status;
        waitpid(r.process, &status, 0);
        rewind(r.out);
        char line[4096];
        while (fgets(line, sizeof line, r.out)) {
            char name[256], example[2048] = "";
            FunctionStats s;
            if (sscanf(line, "F\t%255[^\t]\t%d\t%d\t%d\t%d\t%d\t%d\t%lg\t%2047[^\n]", name, &s.calls, &s.spoiled, &s.equal, &s.close, &s.rounding, &s.bad, &s.worst, example) < 8) continue;
            FunctionStats& sum = stats[name];
            sum.calls += s.calls; sum.spoiled += s.spoiled; sum.equal += s.equal; sum.close += s.close; sum.rounding += s.rounding; sum.bad += s.bad;
            sum.worst = std::max(sum.worst, s.worst);
            if (sum.example.empty()) sum.example = example;
        }
        fclose(r.out);
        if (status && !known.count(r.test->name)) { broken = true; printf("test %s did not reach its end (status %#x)\n", r.test->name, status); }
    };
    while (next < tests.size() || !running.empty()) {
        if (next < tests.size() && (int)running.size() < o.jobs) {
            Running r = { 0, tests[next++], tmpfile() };
            fflush(stdout);
            r.process = fork();
            if (r.process == 0) Child(r.test, o, r.out);
            running.push_back(r);
            continue;
        }
        siginfo_t info;
        waitid(P_ALL, 0, &info, WEXITED | WNOWAIT);
        for (size_t i = 0; i < running.size(); i++)
            if (running[i].process == info.si_pid) { finish(running[i]); running.erase(running.begin() + i); break; }
    }

    if (Case::sSpoil) {
        long spoiled = 0, noticed = 0;
        for (auto& [name, s] : stats) { spoiled += s.spoiled; noticed += s.bad; }
        printf("%ld of %ld spoiled calls were noticed\n", noticed, spoiled);
        fflush(stdout);
        _exit(noticed < spoiled * 0.99);
    }
    int bad = 0, wrong = 0, bitwise = 0;
    for (auto& [name, s] : stats) {
        bitwise += s.equal == s.calls;
        bool expected = known.count(name);
        if (s.bad) { wrong++; if (!expected) bad++; }
        if (o.all || s.bad || s.rounding * 20 > s.calls)
            printf("%-5s %-46s %6d calls, %5.1f %% equal, %5.1f %% close (%.0e), %5.1f %% rounding, %d bad\n", s.bad ? expected ? "known" : "BAD" : "good", name.c_str(), s.calls,
                100.0 * s.equal / std::max(1, s.calls), 100.0 * s.close / std::max(1, s.calls), s.worst, 100.0 * s.rounding / std::max(1, s.calls), s.bad);
        if (s.bad) printf("      %s\n", s.example.c_str());
    }
    for (const std::string& name : known)
        if (auto it = stats.find(name); it != stats.end() && !it->second.bad && !o.only) printf("%s is good now: take it out of %s\n", name.c_str(), o.known);
    printf("%zu functions in %zu tests: %d equal to the last bit in all calls, %d bad (%d of them known)\n", stats.size(), tests.size(), bitwise, wrong, wrong - bad);
    fflush(stdout);
    _exit(bad || broken ? 1 : 0);       // the game never destroys its global objects
}
