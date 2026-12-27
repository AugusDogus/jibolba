// Included before lib/gfx/render_worker.cpp of Aurora (extern/CMakeLists.txt). Its thread waits for work with condition_variable::wait_for, a millisecond at a time, and
// has nothing to do when that is over: 1,000 wakes a second for as long as the program runs. Work wakes it anyway, so a second does as well.
#pragma once
#include AURORA_RENDER_WORKER
#include <condition_variable>
#include <thread>
#define wait_for(lock, time, ...) wait_for(lock, std::chrono::seconds(1), __VA_ARGS__)
