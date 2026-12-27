#include "driver.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include <fcntl.h>
#include <string>
#include <ucontext.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>

std::vector<Keys> gGiven;

namespace {
enum { kStackSize = 8 << 20 };
ucontext_t sGame, sPlayer;
void (*sPlay)();
Keys sNow;
long long sLast = -1;
bool sEnded;

void Run() { sPlay(); sEnded = true; swapcontext(&sPlayer, &sGame); }

void Read(PadState* pads)
{
    // Retraces in which the game did not read count for what it read last.
    if (int missed = (int)(gRetraces - sLast - 1)) {
        if (gGiven.empty()) gGiven.push_back({ missed, 0, 0, 0 });
        else gGiven.back().count += missed;
    }
    sLast = gRetraces;
    sNow = { 1, 0, 0, 0 };
    if (!sEnded) swapcontext(&sGame, &sPlayer);
    Keys__Add(gGiven, sNow);
    Keys__ToPad(sNow, pads);
}
}

void Driver__Start(void (*play)())
{
    sPlay = play;
    getcontext(&sPlayer);
    sPlayer.uc_stack.ss_sp = mmap(0, kStackSize, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    sPlayer.uc_stack.ss_size = kStackSize;
    sPlayer.uc_link = 0;
    makecontext(&sPlayer, Run, 0);
    gPadSource = Read;
}

void Driver__Give(U16 buttons, int x, int y)
{
    sNow = { 1, buttons, (S8)x, (S8)y };
    swapcontext(&sPlayer, &sGame);
}

long long Driver__Given() { long long n = 0; for (const Keys& k : gGiven) n += k.count; return n; }

std::vector<Keys> Driver__Since(long long start)
{
    std::vector<Keys> keys;
    for (Keys k : gGiven) {
        long long left = k.count - start;
        start = start > k.count ? start - k.count : 0;
        if (left <= 0) continue;
        if (left < k.count) k.count = (int)left;
        keys.push_back(k);
    }
    return keys;
}

void Driver__OwnFiles()
{
    for (int file = 3; file < 64; file++) {
        struct stat status;
        if (fstat(file, &status) || !S_ISREG(status.st_mode) || (fcntl(file, F_GETFL) & O_ACCMODE) != O_RDONLY) continue;
        off_t at = lseek(file, 0, SEEK_CUR);
        int own = open(("/proc/self/fd/" + std::to_string(file)).c_str(), O_RDONLY | O_CLOEXEC);
        if (own < 0) continue;
        lseek(own, at, SEEK_SET);
        dup2(own, file);
        close(own);
    }
}
