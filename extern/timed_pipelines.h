// Included before lib/gfx/pipeline_cache.cpp of Aurora (extern/CMakeLists.txt). A draw whose pipeline is not compiled yet waits there on a condition_variable, on the thread that
// reads the commands. The time of that goes to Gx__WaitedForPipeline (src/sdk/gx_main.cpp), so that a player's log can say what his game stopped for.
#pragma once
#include <condition_variable>
#include <mutex>
extern "C" long long Gx__PipelineClock();
extern "C" void Gx__WaitedForPipeline(long long from);
namespace std {
struct timed_condition_variable : condition_variable {
    template <class Condition> void wait(unique_lock<mutex>& lock, Condition condition)
    {
        if (condition()) return;
        const long long from = Gx__PipelineClock();
        condition_variable::wait(lock, condition);
        Gx__WaitedForPipeline(from);
    }
};
}
#define condition_variable timed_condition_variable
