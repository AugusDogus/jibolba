#include "pace.h"
#include "options/options.h"
#include "overlay.h"
#include "sdk/gx_between.h"
#include "sdk/gx_main.h"
#include "sdk/os_thread.h"
#include "sdk/os_time.h"
#include "sdk/vi.h"
#include "window.h"
#include <SDL3/SDL_timer.h>
#include <algorithm>
#include <chrono>
#include <deque>
#include <string.h>

namespace {
constexpr long long kSecond = 1000000000, kMillisecond = 1000000;
constexpr long long kRetrace = kTicksPerRetrace * kSecond / kTicksPerSecond;
constexpr long long kMostLate = 3 * kRetrace;           // the game catches up with so much; what is more counts as time that did not pass
constexpr long long kMostDelay = 2 * kRetrace;
constexpr long long kReserve = 3 * kMillisecond / 2;    // between the usual moment when a picture is ready and its time
constexpr long long kUpdateWhileLoading = kSecond / 20;

long long sStart;                       // when retrace 0 was
long long sBegan;                       // the retrace after which the present picture began
long long sLastUpdate;
long long sDelay = 8 * kMillisecond;
std::deque<long long> sWaiting;         // for each picture that is not shown yet: the retrace from which sDelay counts
bool sSixty;
bool sKeeps;                            // the commands of the present picture are kept, and no picture is open
long long sSixtyTakes;                  // to send a picture of the game with the one in between, as a mean
bool sHandedOver;                       // the present picture, before the game waited for its retraces
FILE* sLog;
pace::Counts sCounts;

long long Now() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
long long TimeOf(long long retrace) { return sStart + retrace * kTicksPerRetrace * 2000 / 81; }      // 81 ticks are 2 microseconds

void Update()
{
    window::Update();
    if (window::IsResting()) {
        long long from = Now();
        window::Rest();
        sStart += Now() - from;
        sCounts.rested += Now() - from;
    }
    sLastUpdate = Now();
}

void SleepUntil(long long time)
{
    long long left = time - Now();
    if (left > 0) SDL_DelayPrecise(left);
}

void WaitForRetrace()
{
    long long late = Now() - TimeOf(gRetraces + 1);
    if (late > kMostLate) {
        sStart += late;
        sCounts.lost += late;
    }
    // The game reads the controllers right after the retrace, so this is the moment to look for news.
    SleepUntil(TimeOf(gRetraces + 1) - kMillisecond);
    Update();
    SleepUntil(TimeOf(gRetraces + 1));
}

// While the game loads it may not wait for a long time. The system must not think that the program hangs.
void Poll() { if (Now() - sLastUpdate > kUpdateWhileLoading) Threads__OnHostStack(Update); }

// The game may draw only into an open picture. There is none while the window is gone; then the game waits here.
void Begin()
{
    while (!gx_main::BeginPicture()) {
        long long from = Now();
        SleepUntil(from + 10 * kMillisecond);
        sStart += Now() - from;
        sCounts.rested += Now() - from;
        Update();
    }
}

void Learn()
{
    for (const gx_main::Shown& p : gx_main::TakeShown()) {
        long long needed = p.ready - sWaiting.front() + kReserve;
        sWaiting.pop_front();
        sDelay = std::clamp(std::max(sDelay - sDelay / 160, needed), 0ll, kMostDelay);
        sCounts.pictures++;
        overlay::Count(p.shown);
        if (p.shown - p.due > kMillisecond) sCounts.late++;
        if (sLog) fprintf(sLog, "%.3f %.3f %.3f %.3f\n", p.due / 1e6, p.ready / 1e6, p.shown / 1e6, sDelay / 1e6);
    }
}

void Show(long long retrace)
{
    sWaiting.push_back(retrace);
    if (Vi__Next().black) gx_main::Blacken();
    overlay::Draw();
    gx_main::EndPictureAt(retrace + sDelay);
}

void HandOver()
{
    Learn();
    if (!sKeeps) Show(TimeOf(sBegan));
    else {
        // If the computer or its graphics card is not fast enough for 60 pictures, those of the game go first, or the game would become slow. Soon it is tried
        // again. A single step may take longer than its two retraces: the next ones catch up.
        long long from = Now();
        bool between = gx_between::End() && sWaiting.size() < 2 && from + sSixtyTakes < TimeOf(sBegan) + 2 * kRetrace + 12 * kMillisecond;
        if (between) {
            Begin();
            gx_between::SendBetween();
            Show(TimeOf(sBegan));
            sCounts.between++;
        }
        Begin();
        gx_between::SendReal();
        Show(TimeOf(sBegan) + kRetrace);
        sSixtyTakes += between ? (Now() - from - sSixtyTakes) / 8 : -sSixtyTakes / 8;
    }
    if (sSixty && !sKeeps) gx_between::Forget();
    sKeeps = sSixty;
    if (sKeeps) gx_between::Begin();
    else Begin();
}

void OnPictureDrawn()
{
    Threads__OnHostStack(HandOver);
    sHandedOver = true;
}
void OnEndPicture()
{
    if (!sHandedOver) {
        sBegan = gRetraces;
        Threads__OnHostStack(HandOver);
    }
    sHandedOver = false;
    sBegan = gRetraces;
}
}

namespace pace {

void Start()
{
    sStart = sLastUpdate = Now();
    options::Provide("framerate", [](const char* value) { sSixty = !strcmp(value, "60"); });
    overlay::Start();
    gWaitForDueTime = [] { Threads__OnHostStack(WaitForRetrace); };
    Threads__OnPoll(Poll);
    gx_main::OnPictureDrawn(OnPictureDrawn);
    gx_main::OnEndPicture(OnEndPicture);
    Begin();
}

Counts Read()
{
    Counts now = sCounts;
    now.delay = sDelay / 1e6;
    return now;
}
void Log(FILE* file) { sLog = file; }
}
