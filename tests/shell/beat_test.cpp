// Plays the game's times on computers, screens and sound devices of every kind, in counted time: Beat and SoundQueue of src/shell, with a game, a drawing thread, a screen and a device made here.
// What a player would see and hear has limits for each of them. Real time says little about this on a computer that others use as well; these runs are the same everywhere.
//   beat_test [NAME]: with a name only that one, and more about it
#include "shell/beat.h"
#include "shell/sound_queue.h"
#include <algorithm>
#include <deque>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <vector>

namespace {
constexpr double kMs = 1e6, kSecond = 1e9;

// How long a thread that is ready waits for a processor, in ms: the most in half, 9 of 10, 99 of 100, 999 of 1000 and all cases.
struct Waits { double half, most90, most99, most999, all; };
constexpr Waits kNone = {}, kDesktop = { 0.3, 1, 2.7, 5.2, 10 },       // measured in programs of a desktop with 66 threads wanting its 32 processors
    kBusy = { 0.5, 3, 8, 15, 30 }, kVeryBusy = { 0.5, 6, 30, 50, 80 };  // the second: the first thread of the game behind builds with three times its weight
struct Stops { double every, length; };                                 // of the game, seconds and ms: a slow drive, or no processor at all
struct Device { double rate, piece, clock, late; int together; };       // pairs a second, pairs at a time, seconds of its own in one, ms by which a piece comes late by chance, so many pieces at once
constexpr Device kUsual = { 44100, 1024, 1, 0, 1 };

struct Limits {
    int gaps;                   // in the sound
    double joints;              // a minute
    double lost;                // ms a minute
    int changes;                // from 60 to 30 pictures
    double uneven;              // of the refreshes, %: not the picture that should be there
    double sound;               // ms by which it may be behind its picture, usually
};
struct Case {
    const char* name;
    Waits waits;
    Stops stops;
    double game, draw;          // ms of work for one picture of the game, and to draw one
    double screen;              // refreshes a second
    bool tells;                 // when it refreshes
    Device device;
    Limits most;
};

const Case kCases[] = {
    { "a quiet computer", kNone, {}, 2.3, 4.5, 60, true, kUsual, { 0, 0.4, 0, 0, 0.05, 90 } },
    { "a screen that tells nothing", kNone, {}, 2.3, 4.5, 60, false, kUsual, { 0, 0.4, 0, 0, 0.3, 90 } },
    { "a busy desktop", kDesktop, {}, 2.3, 4.5, 60, true, kUsual, { 0, 0.4, 0, 0, 0.5, 90 } },
    { "the same, the screen tells nothing", kDesktop, {}, 2.3, 4.5, 60, false, kUsual, { 0, 0.4, 0, 0, 4, 90 } },
    { "a screen of 59.94", kDesktop, {}, 2.3, 4.5, 59.94, true, kUsual, { 0, 0.4, 0, 0, 0.5, 90 } },
    { "a screen of 120", kDesktop, {}, 2.3, 4.5, 120, true, kUsual, { 0, 0.4, 0, 0, 3, 90 } },
    { "a screen of 144", kDesktop, {}, 2.3, 4.5, 144, true, kUsual, { 0, 0.4, 0, 0, 0.5, 90 } },
    { "a busier one", kBusy, {}, 2.3, 4.5, 60, true, kUsual, { 0, 2, 0, 0, 8, 90 } },
    { "a very busy one", kVeryBusy, {}, 2.3, 4.5, 60, true, kUsual, { 0, 40, 0, 10, 15, 95 } },
    { "50 ms late every 2 s", kDesktop, { 2, 50 }, 2.3, 4.5, 60, true, kUsual, { 0, 30, 0, 0, 5, 90 } },
    { "100 ms late every 7 s", kDesktop, { 7, 100 }, 2.3, 4.5, 60, true, kUsual, { 0, 60, 0, 0, 4, 110 } },
    { "250 ms late every 20 s", kDesktop, { 20, 250 }, 2.3, 4.5, 60, true, kUsual, { 0, 80, 0, 0, 4, 100 } },
    { "two seconds late every 60 s", kDesktop, { 60, 2000 }, 2.3, 4.5, 60, true, kUsual, { 5, 20, 2000, 0, 4, 90 } },
    { "a slow graphics card", kDesktop, {}, 3, 12, 60, true, kUsual, { 0, 0.4, 0, 1, 1, 90 } },
    { "one too slow for 60", kDesktop, {}, 3, 20, 60, true, kUsual, { 0, 0.4, 0, 2, 1, 90 } },
    { "a processor too slow for the game", kNone, {}, 40, 4.5, 60, true, kUsual, { 0, 2500, 12000, 2, 25, 90 } },
    { "small pieces of sound", kDesktop, {}, 2.3, 4.5, 60, true, { 48000, 256, 1.0003, 0, 1 }, { 0, 1, 0, 0, 0.5, 90 } },
    { "large ones", kDesktop, {}, 2.3, 4.5, 60, true, { 44100, 4096, 0.9998, 5, 1 }, { 0, 1, 0, 0, 0.5, 160 } },
    { "a device that takes two at once", kDesktop, {}, 2.3, 4.5, 60, true, { 44100, 1024, 1, 0, 2 }, { 0, 1, 0, 0, 0.5, 90 } },
    { "one that takes three at once", kDesktop, {}, 2.3, 4.5, 60, true, { 44100, 1024, 1, 0, 3 }, { 0, 1, 0, 0, 0.5, 90 } },
    { "one that comes up to 40 ms late", kDesktop, {}, 2.3, 4.5, 60, true, { 44100, 1024, 1, 40, 1 }, { 0, 1, 0, 0, 0.5, 90 } },
    { "a clock 0.1 % slow", kDesktop, {}, 2.3, 4.5, 60, true, { 44100, 1024, 1.001, 0, 1 }, { 0, 1, 0, 0, 0.5, 90 } },
    { "a clock 0.1 % fast", kDesktop, {}, 2.3, 4.5, 60, true, { 44100, 1024, 0.999, 0, 1 }, { 0, 1, 0, 0, 0.5, 90 } },
};

unsigned sSeed;
double Chance() { sSeed = sSeed * 1103515245u + 12345u; return ((sSeed >> 16 & 0x7FFF) + 0.5) / 32768; }
double Wait(const Waits& w)
{
    const double x = Chance(), at[] = { 0, 0.5, 0.9, 0.99, 0.999, 1 }, is[] = { 0, w.half, w.most90, w.most99, w.most999, w.all };
    for (int i = 0; i < 5; i++) if (x <= at[i + 1]) return (is[i] + (is[i + 1] - is[i]) * (x - at[i]) / (at[i + 1] - at[i])) * kMs;
    return 0;
}

int sBad;
bool sTalks;
void Check(const char* name, const char* what, double is, double most)
{
    if (is <= most) return;
    printf("BAD  %s: %s is %.4g, more than %.4g\n", name, what, is, most);
    sBad++;
}

// The device, and the ear behind it.
struct Sound {
    SoundQueue queue;
    Device device;
    double next = 3 * kMs, rest = 0, phase = 0, slowest = 9, fastest = 0;
    int number = 0;
    float last = 0, jump = 0;
    std::vector<double> behind;         // ms from the retrace of a sound to the device

    static double sAhead;               // phase of what the game lends while it stands still
    static Sound* sSound;
    explicit Sound(const Device& d) : device(d)
    {
        sSound = this;
        queue.Lend([](bool anew, short (*pairs)[2]) {
            if (anew) sAhead = sSound->phase;
            Make(sAhead, pairs);
            return true;
        });
        queue.Start(d.piece / d.rate);
    }
    static void Make(double& phase, short (*pairs)[2])
    {
        for (int i = 0; i < 160; i++) {
            pairs[i][0] = pairs[i][1] = (short)lrint(10000 * sin(phase) + 6000 * sin(phase * 1.4983));
            phase += 2 * M_PI * 220 / SoundQueue::kPairsPerSecond;
        }
    }
    void Until(double time)
    {
        for (;;) {
            const double at = next + device.late * kMs * Chance();
            if (at > time) return;
            for (int i = 0; i < device.together; i++) Piece();
            next += device.together * device.piece / device.rate * device.clock * kSecond;
        }
    }
    void Piece()
    {
        const double seconds = device.piece / device.rate, speed = queue.Speed(seconds);
        if (next > 5 * kSecond) { slowest = std::min(slowest, speed); fastest = std::max(fastest, speed); behind.push_back(queue.Read().waiting * 1000); }
        rest += seconds * SoundQueue::kPairsPerSecond * speed;
        std::vector<float> pairs((int)rest * 2);
        queue.Take((float (*)[2])pairs.data(), (int)rest);
        rest -= (int)rest;
        for (size_t i = 0; i < pairs.size(); i += 2) { jump = std::max(jump, fabsf(pairs[i] - last)); last = pairs[i]; }
    }
    void Tick()
    {
        short pairs[160][2];
        Make(phase, pairs);
        queue.Put(pairs, 160);
    }
};

double Sound::sAhead;
Sound* Sound::sSound;

struct Picture { double due, base, handed, ready, shown, content; };

void Run(const Case& c)
{
    constexpr double kLength = 300;
    constexpr double kCompositor = 4 * kMs, kPresent = 1 * kMs;     // a desktop takes the pictures so long before the refresh; from its time until a picture is handed over
    sSeed = 1;
    static Beat beat;
    static Sound* sound;
    delete sound;
    sound = new Sound(c.device);
    beat.Start(0, 0);
    double now = 0, drawingFree = 0, ticksDue = 0, nextStop = c.stops.every ? c.stops.every * kSecond : 1e30;
    std::deque<Picture> waiting;
    std::vector<Picture> shown;
    std::vector<bool> at60;
    const double period = kSecond / c.screen, phase = 0.37 * period;
    auto retrace = [&](long long n) {
        const double seen = phase + floor((now - phase) / period) * period;
        if (c.tells && seen > 0) beat.Refreshed(n - 1, (long long)seen, (long long)period);
        const long long lost = beat.Read().lost;
        const double at = (double)beat.Next(n, (long long)now);
        if (beat.Read().lost > lost) { sound->Until(now); sound->queue.GiveUp((beat.Read().lost - lost) / kSecond); }
        now = std::max(now, at) + (at > now ? Wait(c.waits) : 0);
        sound->Until(now);
        for (ticksDue += 16.6833 / 5; ticksDue >= 1; ticksDue--) sound->Tick();
    };
    auto show = [&](double base, double handed, double content) {
        if (waiting.size() == 2) now = std::max(now, waiting.front().shown);
        Picture p = { base + beat.Delay(), base, waiting.empty() ? handed : -1, 0, 0, content };
        p.ready = std::max(now, drawingFree) + Wait(c.waits) + c.draw * kMs * (0.8 + 0.4 * Chance());
        p.shown = std::max(p.ready, p.due + (p.due > p.ready ? Wait(c.waits) : 0)) + kPresent;
        drawingFree = p.shown;
        waiting.push_back(p);
        shown.push_back(p);
        at60.push_back(beat.Read().sixty);
    };
    auto learn = [&] {
        for (; !waiting.empty() && waiting.front().shown <= now; waiting.pop_front()) {
            const Picture& p = waiting.front();
            beat.Ready((long long)(p.ready - p.base), p.handed < 0 ? -1 : (long long)(p.ready - p.handed));
        }
    };
    for (long long n = 0; now < kLength * kSecond; n += 2) {
        now += c.game * kMs * (0.8 + 0.4 * Chance()) + Wait(c.waits) * 0.5;
        if (now > nextStop) { now += c.stops.length * kMs; nextStop += c.stops.every * kSecond; }
        learn();
        const double handed = now;
        if (beat.ShowsBetween(n, (long long)now, (int)waiting.size())) show((double)beat.TimeOf(n), handed, n - 1);
        learn();
        show((double)beat.TimeOf(n + 1), handed, n);
        retrace(n + 1);
        retrace(n + 2);
    }
    // What the screen has: at each refresh the last picture that was there in time. Each should go on by as much as the retraces do.
    size_t i = 0;
    int refreshes = 0, uneven = 0, seconds = 0, inSecond = 0;
    const double times = Beat::kRetrace / period;
    const bool multiple = fabs(times - round(times)) < 0.01;
    const double motion = multiple ? 1 / round(times) : 1 / times, off = multiple ? 0.6 : 1.01;     // a rate that is no multiple cannot be even
    double before = -1, debt = 0;
    for (double t = phase + ceil(20 * kSecond / period) * period; t < now - kSecond; t += period, refreshes++) {
        while (i + 1 < shown.size() && shown[i + 1].shown <= t - kCompositor) i++;
        const double is = shown[i].content;
        if (before >= 0) {
            debt += motion - (is - before);
            const bool bad = fabs(debt) > off + !at60[i];
            if (bad) { uneven++; inSecond++; debt = 0; }
        }
        before = is;
        if (refreshes % (int)c.screen == 0) { seconds += inSecond > 1; inSecond = 0; }
    }
    const Beat::Counts b = beat.Read();
    const SoundQueue::Counts s = sound->queue.Read();
    const double minutes = kLength / 60;
    std::sort(sound->behind.begin(), sound->behind.end());
    const double behind = sound->behind[sound->behind.size() / 2] - beat.Delay() / kMs;
    printf("%-34s sound: %d gaps, %d bridged, %.0f joints a minute, speed %.4f to %.4f, %.0f ms behind; %.0f ms lost a minute, %d times to 30 (%.0f %%), %.0f left out a minute, delay %.0f ms, %.2f %% uneven, %d bad seconds\n",
        c.name, s.gaps, s.bridged, (s.doubled + s.cut) / minutes, sound->slowest, sound->fastest, behind, b.lost / kMs / minutes, b.changes, 100 * b.at30 / 59.94 / kLength, b.leftOut / minutes, beat.Delay() / kMs,
        100.0 * uneven / refreshes, seconds);
    if (sTalks) for (const Picture& p : shown) printf("%.1f %.3f %.3f %.3f\n", p.content, p.due / kMs, p.ready / kMs, p.shown / kMs);
    Check(c.name, "the change of the sound's speed", std::max(fabs(1 - sound->slowest), fabs(1 - sound->fastest)), SoundQueue::kMostOff + 1e-9);
    Check(c.name, "the largest jump in the sound", sound->jump, 0.05);
    Check(c.name, "gaps in the sound", s.gaps, c.most.gaps);
    Check(c.name, "joints in the sound a minute", (s.doubled + s.cut) / minutes, c.most.joints);
    Check(c.name, "ticks without room", s.dropped, 0);
    Check(c.name, "sound behind its picture, ms", behind, c.most.sound);
    Check(c.name, "time lost a minute, ms", b.lost / kMs / minutes, c.most.lost);
    Check(c.name, "changes to 30 pictures", b.changes, c.most.changes);
    Check(c.name, "refreshes with the wrong picture, %", 100.0 * uneven / refreshes, c.most.uneven);
}
}

int main(int count, char** arguments)
{
    sTalks = count > 1;
    for (const Case& c : kCases) if (count == 1 || !strcmp(arguments[1], c.name)) Run(c);
    printf(sBad ? "%d faults\n" : "all good\n", sBad);
    return sBad != 0;
}
