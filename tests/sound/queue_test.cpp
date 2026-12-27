// Plays a tone through SoundQueue (src/shell/sound_queue.h) with a game and a device whose clocks, delays and speeds differ, in counted time. Nobody hears it.
// The tone must not break off unless the game stands still for long, no sample may jump, and after the start the amount that waits must stay near its aim.
#include "shell/sound_queue.h"
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <vector>

namespace {
struct Case {
    const char* name;
    double seconds;
    double rate, piece;             // of the device: pairs a second by its own clock, and pairs at a time
    double clock;                   // the device's second lasts so many real ones
    double gameSpeed;               // retraces come at 59.94 * this
    double jitter;                  // seconds by which a retrace may be late, by chance
    double stallEvery, stall;       // seconds; less than 0: half of it to all of it, by chance. What is later than three retraces is not made good, as in src/shell/pace.cpp
    bool silent;                    // nothing to hear
    int gaps;                       // expected
    double slowest, fastest;        // limits of the speed after 5 s
};
const Case kCases[] = {
    { "equal clocks", 300, 48000, 1024, 1, 1, 0, 0, 0, false, 0, 0.996, 1.004 },
    { "device 1 % slow", 300, 48000, 1024, 1.01, 1, 0, 0, 0, false, 0, 0.99, 1.016 },
    { "device 1 % fast", 300, 48000, 1024, 0.99, 1, 0, 0, 0, false, 0, 0.9, 1.01 },
    { "small pieces, late retraces", 300, 48000, 256, 1.0003, 1, 0.012, 0, 0, false, 0, 0.98, 1.01 },
    { "large pieces", 300, 44100, 4096, 0.9998, 1, 0.005, 0, 0, false, 0, 0.99, 1.01 },
    { "192 kHz", 60, 192000, 4096, 1, 1, 0.005, 0, 0, false, 0, 0.99, 1.01 },
    { "50 ms late every 7 s", 300, 48000, 1024, 1.0002, 1, 0.004, 7, 0.05, false, 1, 0.6, 1.016 },
    { "a game at 85 %", 120, 48000, 1024, 1, 0.85, 0, 0, 0, false, 0, 0.75, 1 },
    { "60 to 120 ms late, often", 120, 48000, 1024, 1, 1, 0.01, 0.6, -0.12, false, 5, 0.5, 1.016 },
    { "300 ms late every 20 s", 119, 48000, 1024, 1, 1, 0, 20, 0.3, false, 5, 0.7, 1.016 },
    { "the same in silence", 119, 48000, 1024, 1, 1, 0, 20, 0.3, true, 0, 0.7, 1.016 },
};
int sBad;
unsigned sSeed = 1;
double Chance() { sSeed = sSeed * 1103515245u + 12345u; return (sSeed >> 16 & 0x7FFF) / 32768.0; }

struct Tone {
    double phase = 0;
    void Put(SoundQueue& queue, bool silent)
    {
        short pairs[160][2];
        for (auto& p : pairs) {
            p[0] = p[1] = silent ? 0 : (short)lrint(16000 * sin(phase));
            phase += 2 * M_PI * 440 / SoundQueue::kPairsPerSecond;
        }
        queue.Put(pairs, 160);
    }
};
const float kMostJump = 16000 / 32768.0f * 2 * M_PI * 440 / SoundQueue::kPairsPerSecond * 1.1f + 1.0f / 160;

struct Ear {
    float last = 0, jump = 0;
    void Take(SoundQueue& queue, int count)
    {
        std::vector<float> pairs(count * 2);
        queue.Take((float (*)[2])pairs.data(), count);
        for (int i = 0; i < count; i++) {
            jump = std::max(jump, fabsf(pairs[i * 2] - last));
            last = pairs[i * 2];
        }
    }
};

void Check(bool good, const char* name, const char* what)
{
    if (good) return;
    printf("BAD  %s: %s\n", name, what);
    sBad++;
}

void Run(const Case& c)
{
    static SoundQueue queue;
    Tone tone;
    Ear ear;
    queue.Start(c.piece / c.rate);
    const double retrace = 1 / 59.94 / c.gameSpeed, piece = c.piece / c.rate * c.clock;
    double due = 0, start = 0, nextRetrace = retrace, nextPiece = 0.003, stall = c.stallEvery ? c.stallEvery : 1e9, rest = 0, slowest = 9, fastest = 0, waiting = 0;
    long long number = 1;
    int measured = 0;
    while (std::min(nextRetrace, nextPiece) < c.seconds) {
        if (nextRetrace <= nextPiece) {
            for (due += 16.6833 / 5; due >= 1; due--) tone.Put(queue, c.silent);
            double at = start + ++number * retrace, came = std::max(at + c.jitter * Chance(), nextRetrace);
            if (came > stall) { came += c.stall < 0 ? -c.stall * (1 + Chance()) / 2 : c.stall; stall += c.stallEvery; }
            if (came - at > 3 / 59.94) start += came - at;
            nextRetrace = came;
        } else {
            const double seconds = c.piece / c.rate, speed = queue.Speed(seconds);
            rest += seconds * SoundQueue::kPairsPerSecond * speed;
            ear.Take(queue, (int)rest);
            rest -= (int)rest;
            if (nextPiece > 5) {
                slowest = std::min(slowest, speed);
                fastest = std::max(fastest, speed);
            }
            if (nextPiece > c.seconds / 2) { waiting += queue.Read().waiting - queue.Read().aim; measured++; }
            nextPiece += piece;
        }
    }
    SoundQueue::Counts n = queue.Read();
    waiting = waiting / measured * 1000 + c.piece / c.rate * 1000;      // it was read behind Take, the aim is meant before
    printf("%-28s %d gaps, speed %.4f to %.4f, %+.1f ms from an aim of %.0f ms, largest jump %.3f\n", c.name, n.gaps, slowest, fastest, waiting, n.aim * 1000, ear.jump);
    Check(n.gaps == c.gaps, c.name, "another number of gaps than expected");
    Check(slowest >= c.slowest && fastest <= c.fastest, c.name, "the speed left its limits");
    Check(ear.jump <= kMostJump, c.name, "a click");
    Check(n.dropped == 0, c.name, "sound was left out");
    Check(c.gameSpeed != 1 || c.stall || fabs(waiting) < 12, c.name, "the amount that waits is not near its aim");
}

void Rests()
{
    static SoundQueue queue;
    Tone tone;
    Ear ear;
    queue.Start(0.02);
    for (int i = 0; i < 400; i++) { tone.Put(queue, false); queue.Speed(0.005); ear.Take(queue, i < 12 ? 0 : 160); }
    double before = queue.Read().waiting;
    queue.Rest(true);
    ear.Take(queue, 640);
    Check(ear.last == 0, "rest", "it does not fade out");
    ear.Take(queue, 32000);
    Check(queue.Read().waiting > before - 0.006, "rest", "the sound that waits is lost");
    queue.Rest(false);
    float loudest = 0;
    for (int i = 0; i < 200; i++) { tone.Put(queue, false); queue.Speed(0.005); ear.Take(queue, 160); loudest = std::max(loudest, fabsf(ear.last)); }
    Check(loudest > 0.4f, "rest", "the sound does not come back");
    Check(ear.jump <= kMostJump, "rest", "a click");
    Check(queue.Read().gaps == 0, "rest", "a rest was counted as a gap");
}

void TooFast()
{
    static SoundQueue queue;
    Tone tone;
    Ear ear;
    queue.Start(0.02);
    for (int i = 0; i < 2000; i++) { tone.Put(queue, false); tone.Put(queue, false); queue.Speed(0.005); ear.Take(queue, 160); }
    Check(queue.Read().waiting <= 0.52 && queue.Read().dropped > 0, "too fast", "more waits than there is room for");
}
}

int main()
{
    for (const Case& c : kCases) Run(c);
    Rests();
    TooFast();
    printf(sBad ? "%d faults\n" : "all good\n", sBad);
    return sBad != 0;
}
