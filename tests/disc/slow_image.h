#pragma once
// An image on a drive that is asleep or busy with others: what nobody has read yet takes a while, and then the system has it in memory. For jibolba --slow-disc.
#include "sdk/disc_image.h"
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

struct SlowImage : DiscImage {
    enum { kBlock = 128 << 10 };
    inline static std::unique_ptr<DiscImage> (*sOpen)(const std::string&);
    inline static int sMilliseconds;
    inline static std::mutex sMutex;
    inline static std::vector<bool> sInMemory;

    std::unique_ptr<DiscImage> image;
    long long Size() override { return image->Size(); }
    bool Read(void* to, long long offset, size_t size) override
    {
        bool waits = false;
        {
            std::lock_guard lock(sMutex);
            for (size_t block = offset / kBlock; block * kBlock < offset + size; block++) {
                if (block >= sInMemory.size()) sInMemory.resize(block + 1);
                waits |= !sInMemory[block];
                sInMemory[block] = true;
            }
        }
        if (waits) std::this_thread::sleep_for(std::chrono::milliseconds(sMilliseconds));
        return image->Read(to, offset, size);
    }
    static void Use(int milliseconds)       // for every image that is opened from now on
    {
        sMilliseconds = milliseconds;
        sOpen = gOpenFile;
        gOpenFile = [](const std::string& path) -> std::unique_ptr<DiscImage> {
            std::unique_ptr<SlowImage> slow(new SlowImage);
            slow->image = sOpen(path);
            if (!slow->image) return 0;
            return slow;
        };
    }
};
