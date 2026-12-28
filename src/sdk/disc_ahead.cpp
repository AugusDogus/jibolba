#include "disc_ahead.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace {
constexpr long long kPiece = 128 << 10;
constexpr std::chrono::milliseconds kBetweenPieces(2);     // so that others get the drive as well: the 110 MB take a few seconds

std::mutex sMutex;
std::condition_variable sNews;
std::deque<disc_ahead::Part> sWanted;
std::vector<disc_ahead::Part> sEarly;
size_t sNext;                           // of sEarly
std::unique_ptr<DiscImage> (*sOpen)();

void Run()
{
    std::unique_ptr<DiscImage> image;
    std::vector<char> bytes(kPiece);
    disc_ahead::Part part = {};
    for (;;) {
        bool early = false;
        {
            std::unique_lock lock(sMutex);
            sNews.wait(lock, [&] { return !sWanted.empty() || part.size > 0 || sNext < sEarly.size(); });
            if (!sWanted.empty()) {
                if (part.size > 0) sWanted.push_back(part);
                part = sWanted.front();
                sWanted.pop_front();
            }
            else if (part.size <= 0) part = sEarly[sNext++];
            early = sWanted.empty();
        }
        if (!image) image = sOpen();
        const long long size = std::min(part.size, kPiece);
        if (!image || !image->Read(bytes.data(), part.offset, size)) {      // the game finds out by itself and says so
            image.reset();
            part.size = 0;
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }
        part.offset += size;
        part.size -= size;
        if (early) std::this_thread::sleep_for(kBetweenPieces);
    }
}
}

namespace disc_ahead {

void Start(std::unique_ptr<DiscImage> (*open)(), std::vector<Part> early)
{
    if (sOpen) return;
    sOpen = open;
    sEarly = std::move(early);
    std::thread(Run).detach();          // the program leaves by _exit
}

void Want(Part part)
{
    if (!sOpen || part.size <= 0) return;
    { std::lock_guard lock(sMutex); sWanted.push_back(part); }
    sNews.notify_one();
}

void Again()
{
    if (!sOpen) return;
    { std::lock_guard lock(sMutex); if (sNext == sEarly.size()) sNext = 0; }
    sNews.notify_one();
}
}
