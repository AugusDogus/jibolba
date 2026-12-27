// The clock of the operating system library.
#include "os_time.h"
#include "dvd_callbacks.h"
#include "game/functions.h"
#include "os_thread.h"
#include "vi.h"
#include <chrono>
#include <thread>
#include <time.h>

namespace {
// So much lateness counts. What is more was no time of the game: the system slept or the program was stopped.
enum { kMostLate = 15 * kTicksPerRetrace };
enum { kTicksPerQuestion = 5000 };          // of the counted clock

bool sReal, sHostDate;
long long sNow;                     // the last answer
long long sStart;                   // the host's clock when the game's stood at 0, in ticks
int sPollsPerRetrace, sPolls;

long long HostTicks()
{
    long long ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    return ns / 2000 * 81 + ns % 2000 * 81 / 2000;
}
long long NextRetrace() { return (gRetraces + 1) * kTicksPerRetrace; }
}

void (*gWaitForDueTime)();

void Time__UseHostDate() { sHostDate = true; }

void Time__UseHostClock()
{
    long long counted = gRetraces * kTicksPerRetrace;
    sStart = HostTicks() - (sNow > counted ? sNow : counted);
    sReal = true;
}

long long Time__Ask()
{
    long long now = sReal ? HostTicks() - sStart : gRetraces * kTicksPerRetrace;
    return sNow = (now > sNow ? now : sNow) + (sReal ? 0 : kTicksPerQuestion);
}

bool Time__IsRetraceDue()
{
    if (sPollsPerRetrace && ++sPolls >= sPollsPerRetrace) { sPolls = 0; return true; }
    if (!sReal) return false;
    long long late = HostTicks() - sStart - NextRetrace();
    if (late > kMostLate) sStart += late;
    return late >= 0;
}

void Time__WaitForRetrace()
{
    if (!sReal && gWaitForDueTime) gWaitForDueTime();
    while (sReal && !Time__IsRetraceDue()) {
        long long left = NextRetrace() - (HostTicks() - sStart);
        if (left > 0) std::this_thread::sleep_for(std::chrono::duration<double>((double)left / kTicksPerSecond));
    }
}

void Time__RetraceEvery(int polls) { sPollsPerRetrace = polls; sPolls = 0; }

extern "C" {
long long OSGetTime()
{
    WaitingCall call;
    Threads__Poll();
    return Time__Ask();
}

// The game asks only for the present date, for a save. The counted clock gives the date of the reference, unless the program wants the computer's.
void OSTicksToCalendarTime(long long, void* to)
{
    struct Date { S32 second, minute, hour, day, month, year, weekday, dayOfYear, millisecond, microsecond; };     // OSCalendarTime; month and dayOfYear from 0
    Date date = { 56, 34, 12, 11, 9, 2004, 1, 284, 0, 0 };
    if (sReal || sHostDate) {
        time_t seconds = time(0);
        if (const tm* t = localtime(&seconds)) date = { t->tm_sec, t->tm_min, t->tm_hour, t->tm_mday, t->tm_mon, t->tm_year + 1900, t->tm_wday, t->tm_yday, 0, 0 };
    }
    *(Date*)to = date;
}
}
