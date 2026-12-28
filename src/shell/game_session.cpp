#include "game/functions.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/world.h"
#include "player_log.h"
#include "pace.h"
#include "screen.h"
#include "sdk/dvd.h"
#include "sdk/gx_main.h"
#include "sdk/host_clock.h"
#include "sdk/vi.h"
#include "sound_device.h"
#include "start/platform.h"
#include "stops.h"
#include <stdarg.h>
#include <stdio.h>
#include <algorithm>
#include <string>
#include <thread>
#include <time.h>

namespace {
constexpr long long kSecond = 1000000000, kMillisecond = 1000000;
constexpr int kMostNotes = 5;                       // stretches in a minute
constexpr int kMostStops = 10;                      // of the game, in a minute
constexpr int kMostLines = 3000;                    // two days
constexpr int kManyLeftOut = 6;                     // pictures in between, of the 30 of a second
constexpr long long kLongWait = 100 * kMillisecond;

// What can be counted, up to a moment or between two.
struct Sums {
    long long time, retraces, pictures, late, leftOut, lost, silence, ahead, disc, seen, unseen;
    int changes, at30, gaps, joints, bridged, unlisted;
    Sums operator-(const Sums& s) const
    {
        return { time - s.time, retraces - s.retraces, pictures - s.pictures, late - s.late, leftOut - s.leftOut, lost - s.lost, silence - s.silence, ahead - s.ahead, disc - s.disc, seen - s.seen, unseen - s.unseen,
            changes - s.changes, at30 - s.at30, gaps - s.gaps, joints - s.joints, bridged - s.bridged, unlisted - s.unlisted };
    }
};
struct Extremes {
    long long latest;
    double slowest, fastest;
    void Add(const Extremes& e) { latest = std::max(latest, e.latest); slowest = std::min(slowest, e.slowest); fastest = std::max(fastest, e.fastest); }
};
constexpr Extremes kNone = { 0, 1, 1 };

// What a stop went to, the largest part first (stops.h).
enum StopCause { kStopPipeline, kStopDrawing, kStopDriver, kStopCard, kStopDisc, kStopProcessor, kStopMemory, kStopWork, kStopOther, kStopCauses };
const char* const kStopNames[kStopCauses] = { "for a pipeline", "for the drawing thread", "for the graphics driver", "for the memory card", "for the disc", "for a processor", "for memory", "of work", "for something else" };
struct StopParts { long long time[kStopCauses]; };
StopParts PartsOf(const stops::Stop& s)
{
    StopParts p = {};
    p.time[kStopPipeline] = s.waits[host_waits::kPipeline];
    p.time[kStopDrawing] = s.waits[host_waits::kDrawing];
    p.time[kStopDriver] = std::max(s.waits[host_waits::kDriver] - std::max(s.processor, 0ll), 0ll);       // it cannot be told from a wait for a processor there
    p.time[kStopCard] = s.waits[host_waits::kCard];
    p.time[kStopDisc] = s.waits[host_waits::kDisc];
    p.time[kStopProcessor] = std::max(s.processor, 0ll);
    p.time[kStopWork] = std::max(s.work, 0ll);
    p.time[s.pages > 0 ? kStopMemory : kStopOther] = s.rest;
    return p;
}

struct Place { const void* world; int level; bool operator==(const Place&) const = default; };

Sums sStart, sMinute, sSecond, sStretch;            // where each of them began
Extremes sOfAll, sOfMinute, sOfStretch;
Place sPlace;
bool sIsBad, sIsLoading;
long long sStretchRetrace;
std::string sStretchTime;
int sNotes, sLines;
int sStops;                                         // lines of them in this minute
long long sStopTime[kStopCauses], sStopCount;       // of all

Place Here() { return { gWorld, gGame ? (int)gGame->setup.level : -1 }; }
const char* NameOf(const Place& p) { return p.world && p.level >= 0 ? gLevels[p.level].name : "the menus"; }

Sums Now(Extremes* extremes)
{
    const pace::Counts p = pace::ReadAnew();
    const SoundQueue::Counts s = sound::ReadAnew();
    const screen::Counts c = screen::Read();
    *extremes = { p.beat.latest, s.slowest, s.fastest };
    return { host_clock::Now() - p.rested, gRetraces, p.pictures, p.late, p.beat.leftOut, p.beat.lost, (long long)(s.silence * kSecond), (long long)(s.ahead * kSecond), gDiscTime, c.seen, c.unseen,
        p.beat.changes, (int)p.beat.at30, s.gaps, s.doubled + s.cut, s.bridged, (int)gx_main::LastPicture().unlisted };
}

std::string TimeOfDay()
{
    char text[16] = "";
    const time_t now = time(0);
    if (const tm* t = localtime(&now)) strftime(text, sizeof(text), "%H:%M:%S", t);
    return text;
}

__attribute__((format(printf, 1, 2))) std::string Text(const char* format, ...)
{
    char text[400];
    va_list list;
    va_start(list, format);
    vsnprintf(text, sizeof(text), format, list);
    va_end(list);
    return text;
}

// On another thread: a busy drive may take long for it.
void Write(std::string line)
{
    if (++sLines > kMostLines) return;
    std::thread([line = std::move(line) + "\n"] { fputs(line.c_str(), stdout); fflush(stdout); }).detach();
}

std::string Line(const Sums& s, const Extremes& e)
{
    const double seconds = std::max(1e-3, (double)s.time / kSecond);
    std::string text = Text("%.0f s, %.1f pictures a second, %lld late, %lld left out, %d times to 30 (%.0f s); retraces at most %.0f ms late, %.2f s lost; ",
        seconds, s.pictures / seconds, s.late, s.leftOut, s.changes, s.at30 / 59.94, (double)e.latest / kMillisecond, (double)s.lost / kSecond);
    text += Text("sound: %d gaps (%.2f s), %d joints, speed %.4f to %.4f, %.0f ms wait", s.gaps, (double)s.silence / kSecond, s.joints, e.slowest, e.fastest, sound::Read().aim * 1000);
    if (s.bridged) text += Text(", %d times without the game (%.2f s)", s.bridged, (double)s.ahead / kSecond);
    if (s.unlisted) text += Text("; %d pipelines that the list did not have", s.unlisted);
    if (s.disc > 20 * kMillisecond) text += Text("; disc %.2f s", (double)s.disc / kSecond);
    if (s.seen + s.unseen) text += Text("; the screen missed %lld of %lld", s.unseen, s.seen + s.unseen);
    if (const double load = platform::Load(); load >= 0) text += Text("; load %.0f on %u", load, std::thread::hardware_concurrency());
    return text;
}

std::string Line(const StopParts& p)
{
    int order[kStopCauses];
    for (int i = 0; i < kStopCauses; i++) order[i] = i;
    std::stable_sort(order, order + kStopCauses, [&](int a, int b) { return p.time[a] > p.time[b]; });
    std::string text;
    for (int i : order) if (p.time[i] >= 5 * kMillisecond) text += Text("%s%.2f s %s", text.empty() ? "" : ", ", (double)p.time[i] / kSecond, kStopNames[i]);
    return text;
}

// A line for each time that the game stood still.
void NoteStops()
{
    for (const stops::Stop& s : stops::Take()) {
        const StopParts p = PartsOf(s);
        for (int i = 0; i < kStopCauses; i++) sStopTime[i] += p.time[i];
        sStopCount++;
        if (++sStops > kMostStops) continue;
        std::string text = TimeOfDay() + Text(" %s, retrace %lld: stopped for %.2f s, ", NameOf(Here()), s.retrace, (double)s.length / kSecond) + Line(p);
        if (s.pages > 0) text += Text("; %lld pages of memory", s.pages);
        if (p.time[kStopDrawing] > 20 * kMillisecond && s.drawingWork >= 0)
            text += Text("; the drawing thread worked %.2f s, waited %.2f s for a processor, and else for the graphics driver and the screen", (double)s.drawingWork / kSecond, (double)s.drawingProcessor / kSecond);
        Write(text);
    }
}

void EndStretch(const Sums& now)
{
    if (!sIsBad) return;
    sIsBad = false;
    const Sums s = now - sStretch;
    if (sIsLoading) Write(sStretchTime + Text(" %s: ready after %.1f s, disc %.2f s", NameOf(sPlace), (double)s.time / kSecond, (double)s.disc / kSecond));
    else if (++sNotes <= kMostNotes) Write(sStretchTime + Text(" %s, retrace %lld: ", NameOf(sPlace), sStretchRetrace) + Line(s, sOfStretch));
}

void EndMinute(const Sums& now)
{
    Write(TimeOfDay() + " " + NameOf(Here()) + ": " + Line(now - sMinute, sOfMinute) + (sNotes > kMostNotes ? Text("; %d more bad stretches", sNotes - kMostNotes) : "") + (sStops > kMostStops ? Text("; %d more stops", sStops - kMostStops) : ""));
    sMinute = now;
    sOfMinute = kNone;
    sNotes = sStops = 0;
}
}

namespace player_log {

void Start()
{
    Extremes e;
    sStart = sMinute = sSecond = Now(&e);
    sOfAll = sOfMinute = kNone;
    sPlace = Here();
}

void Retrace()
{
    NoteStops();
    if (gRetraces - sSecond.retraces < 60) return;
    Extremes e;
    const Sums now = Now(&e), s = now - sSecond;
    const Place place = Here();
    const bool loading = place != sPlace;
    const bool bad = s.lost || s.gaps || s.changes || s.leftOut >= kManyLeftOut || e.latest > kLongWait || loading;
    sOfAll.Add(e);
    sOfMinute.Add(e);
    if (!bad) EndStretch(now);
    else if (sIsBad && !loading) sOfStretch.Add(e);
    else {
        EndStretch(sSecond);
        sIsBad = true;
        sIsLoading = loading;
        sStretch = sSecond;
        sStretchTime = TimeOfDay();
        sStretchRetrace = sSecond.retraces;
        sOfStretch = e;
    }
    sPlace = place;
    sSecond = now;
    if (now.time - sMinute.time >= 60 * kSecond) {
        EndStretch(now);
        EndMinute(now);
    }
}

void End()
{
    if (!sStart.time) return;
    Extremes e;
    const Sums now = Now(&e);
    sOfAll.Add(e);
    printf("All of it: %s\n", Line(now - sStart, sOfAll).c_str());
    StopParts all;
    std::copy(sStopTime, sStopTime + kStopCauses, all.time);
    if (sStopCount) printf("The game stopped %lld times for %lld ms or more: %s\n", sStopCount, stops::kLeast / kMillisecond, Line(all).c_str());
}
}
