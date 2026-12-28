#include "pace.h"
#include "beat.h"
#include "options/options.h"
#include "overlay.h"
#include "sdk/host_clock.h"
#include "sdk/gx_between.h"
#include "sdk/gx_main.h"
#include "sdk/os_thread.h"
#include "sdk/os_time.h"
#include "sdk/vi.h"
#include "screen.h"
#include "sound_device.h"
#include "stops.h"
#include "window.h"
#include <algorithm>
#include <deque>
#include <string.h>

using host_clock::kMillisecond, host_clock::Now;

namespace {
constexpr long long kLate = 5 * kMillisecond;
constexpr long long kUpdateWhileLoading = Beat::kSecond / 20;

struct Waiting { long long base, handed; };     // a picture that is not on the screen yet: the time from which the delay counts, when it was handed over, or -1 behind another one

Beat sBeat;
long long sBegan;                       // the retrace after which the present picture began
long long sLastUpdate;
std::deque<Waiting> sWaiting;
bool sSixty;
bool sKeeps;                            // the commands of the present picture are kept, and no picture is open
bool sHandedOver;                       // the present picture, before the game waited for its retraces
FILE* sLog;
long long sRefresh;                     // the last one of the screen that is known
pace::Counts sCounts;

void Rested(long long since)
{
    const long long time = Now() - since;
    sBeat.Rested(time);
    sCounts.rested += time;
}

void Update()
{
    window::Update();
    if (window::IsResting()) {
        const long long from = Now();
        window::Rest();
        Rested(from);
    }
    sLastUpdate = Now();
}

void FollowScreen()
{
    screen::Refresh r;
    if (!screen::Last(&r)) return;
    sBeat.Refreshed(gRetraces, r.time, r.period);
    sRefresh = r.time;
}

void WaitForRetrace()
{
    static long long restedBefore;
    const long long came = Now(), lost = sBeat.Read().lost;
    stops::Ended(gRetraces + 1, came, sCounts.rested - restedBefore);
    FollowScreen();
    long long at = sBeat.Next(gRetraces + 1, came);
    if (const long long given = sBeat.Read().lost - lost) sound::GiveUp(given / 1e9);
    // The game reads the controllers right after the retrace, so this is the moment to look for news.
    host_clock::SleepAbout(at - kMillisecond);
    const long long rested = sCounts.rested;
    Update();
    if (sCounts.rested != rested) at = sBeat.Next(gRetraces + 1, Now());
    host_clock::SleepUntil(at);
    restedBefore = sCounts.rested;
    stops::Began(std::max(at, sCounts.rested != rested ? Now() : came));
}

// While the game loads it may not wait for a long time. The system must not think that the program hangs.
void Poll() { if (Now() - sLastUpdate > kUpdateWhileLoading) Threads__OnHostStack(Update); }

// The game may draw only into an open picture. There is none while the window is gone; then the game waits here.
void Begin()
{
    while (!gx_main::BeginPicture()) {
        const long long from = Now();
        host_clock::SleepAbout(from + 10 * kMillisecond);
        Rested(from);
        Update();
    }
}

void Learn()
{
    for (const gx_main::Shown& p : gx_main::TakeShown()) {
        const Waiting w = sWaiting.front();
        sWaiting.pop_front();
        sBeat.Ready(p.ready - w.base, w.handed < 0 ? -1 : p.ready - w.handed);
        sCounts.pictures++;
        overlay::Count(p.shown);
        if (p.shown - p.due > kLate) sCounts.late++;
        if (sLog) fprintf(sLog, "%.3f %.3f %.3f %.3f %.3f %.3f\n", p.due / 1e6, p.ready / 1e6, p.shown / 1e6, sBeat.Delay() / 1e6, p.woke / 1e6, sRefresh / 1e6);
    }
}

void Show(long long retrace, long long handed)
{
    if (Vi__Next().black) gx_main::Blacken();
    overlay::Draw();
    const long long base = sBeat.TimeOf(retrace);
    const Waiting w = { base, sWaiting.empty() ? handed : -1 };
    if (gx_main::EndPictureAt(base + sBeat.Delay())) sWaiting.push_back(w);
}

void HandOver()
{
    Learn();
    const long long now = Now();
    if (!sKeeps) Show(sBegan, now);
    else {
        if (gx_between::End() && sBeat.ShowsBetween(sBegan, now, (int)sWaiting.size())) {
            Begin();
            gx_between::SendBetween();
            Show(sBegan, now);
            sCounts.between++;
        }
        Begin();
        gx_between::SendReal();
        Show(sBegan + 1, now);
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
    sLastUpdate = Now();
    sBeat.Start(sLastUpdate, gRetraces);
    stops::Start();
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
    now.beat = sBeat.Read();
    now.delay = sBeat.Delay() / 1e6;
    return now;
}
Counts ReadAnew()
{
    const Counts now = Read();
    sBeat.ReadAnew();
    return now;
}
void Log(FILE* file) { sLog = file; }
}
