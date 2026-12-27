#pragma once
// What a picture costs, for picture_run --measure R-R (speed.sh): the time on the clock and of the processor for each picture between two retraces, on Linux for each
// thread. Nothing waits there, so this is what the work takes. Then the most that one picture of the run needed of Aurora's buffers.
#include "sdk/gx_main.h"
#include <algorithm>
#include <map>
#include <stdio.h>
#include <string>
#include <time.h>
#ifdef __linux__
#include <dirent.h>
#endif

class Measure {
public:
    bool Set(const char* retraces) { return sscanf(retraces, "%lld-%lld", &from, &to) == 2; }
    // At the end of each picture.
    void Picture(long long retrace)
    {
        gx_main::Counters n = gx_main::LastPicture();
        for (auto member : { &gx_main::Counters::draws, &gx_main::Counters::vertex_bytes, &gx_main::Counters::index_bytes, &gx_main::Counters::uniform_bytes,
                 &gx_main::Counters::storage_bytes, &gx_main::Counters::texture_bytes })
            most.*member = std::max(most.*member, n.*member);
        pictures++;
        if (from < 0 || retrace < from) return;
        if (!first) {
            first = pictures;
            before = Times();
            begin = Seconds(CLOCK_MONOTONIC);
            return;
        }
        if (retrace < to) return;
        double end = Seconds(CLOCK_MONOTONIC);
        int count = pictures - first;
        printf("measured\t%d pictures\t%.2f ms", count, (end - begin) * 1e3 / count);
        for (auto& [name, time] : Times())
            if (time - before[name] > 1e-5 * count) printf("\t%s %.2f", name.c_str(), (time - before[name]) * 1e3 / count);
        printf("\tclock %.0f %.0f\n", begin * 1e9, end * 1e9);      // nanoseconds, for a profiler
        from = -1;
    }
    void Report() const
    {
        printf("most in one picture: %u draws, vertices %u, indices %u, uniforms %u, arrays %u, textures %u bytes\n", most.draws, most.vertex_bytes, most.index_bytes,
            most.uniform_bytes, most.storage_bytes, most.texture_bytes);
    }

private:
    static double Seconds(clockid_t clock) { timespec t; clock_gettime(clock, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
    // Processor time by the name of the thread, and of the whole program under "all".
    static std::map<std::string, double> Times()
    {
        std::map<std::string, double> times;
#ifdef __linux__
        DIR* threads = opendir("/proc/self/task");
        while (dirent* entry = threads ? readdir(threads) : nullptr) {
            std::string folder = std::string("/proc/self/task/") + entry->d_name;
            char name[32] = "";
            unsigned long long ns = 0;
            if (FILE* in = fopen((folder + "/comm").c_str(), "r")) { fscanf(in, "%31[^\n]", name); fclose(in); }
            if (FILE* in = fopen((folder + "/schedstat").c_str(), "r")) { fscanf(in, "%llu", &ns); fclose(in); }
            if (ns) times[name] += ns * 1e-9;
        }
        if (threads) closedir(threads);
#endif
        times["all"] = Seconds(CLOCK_PROCESS_CPUTIME_ID);
        return times;
    }

    long long from = -1, to = -1;
    int pictures = 0, first = 0;
    std::map<std::string, double> before;
    double begin = 0;
    gx_main::Counters most = {};
};
