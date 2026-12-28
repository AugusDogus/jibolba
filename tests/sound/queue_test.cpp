// Plays a tone through SoundQueue (src/shell/sound_queue.h) with a game and a device whose clocks, delays and speeds differ, in counted time. Nobody hears it.
// The tone must keep its pitch whatever the game does, no sample may jump, it must not break off as long as the game goes on, and the amount that waits must stay near its aim.
// tests/shell/beat_test.cpp plays the queue together with the times of the game.
#include "shell/sound_queue.h"
#include <algorithm>
#include <complex>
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
    double stallEvery, stall;       // seconds; the game makes up for it at once
    bool silent;                    // nothing to hear
    int gaps;                       // expected
    bool lends = false;             // the game lends its sound ahead while it stands still
};
const Case kCases[] = {
    { "equal clocks", 300, 48000, 1024, 1, 1, 0, 0, 0, false, 0 },
    { "device 0.1 % slow", 300, 48000, 1024, 1.001, 1, 0, 0, 0, false, 0 },
    { "device 0.1 % fast", 300, 48000, 1024, 0.999, 1, 0, 0, 0, false, 0 },
    { "device 1 % slow", 300, 48000, 1024, 1.01, 1, 0, 0, 0, false, 0 },
    { "device 1 % fast", 300, 48000, 1024, 0.99, 1, 0, 0, 0, false, 0 },
    { "small pieces, late retraces", 300, 48000, 256, 1.0003, 1, 0.012, 0, 0, false, 0 },
    { "large pieces", 300, 44100, 4096, 0.9998, 1, 0.005, 0, 0, false, 0 },
    { "192 kHz", 60, 192000, 4096, 1, 1, 0.005, 0, 0, false, 0 },
    { "retraces up to 60 ms late", 120, 44100, 1024, 1, 1, 0.06, 0, 0, false, 0 },
    { "80 ms late every 3 s", 300, 48000, 1024, 1.0002, 1, 0.004, 3, 0.08, false, 0 },
    { "a game at 85 %", 120, 48000, 1024, 1, 0.85, 0, 0, 0, false, 0 },
    { "400 ms late every 20 s", 119, 48000, 1024, 1, 1, 0, 20, 0.4, false, 5 },
    { "the same in silence", 119, 48000, 1024, 1, 1, 0, 20, 0.4, true, 0 },
    { "400 ms late, with sound ahead", 119, 48000, 1024, 1, 1, 0, 20, 0.4, false, 0, true },
    { "650 ms late, with sound ahead", 119, 44100, 1024, 1.0003, 1, 0.004, 20, 0.65, false, 0, true },
    { "150 ms late every second", 119, 44100, 1024, 1.0003, 1, 0.004, 1, 0.15, false, 0, true },
    { "a second late, with sound ahead", 119, 48000, 1024, 1, 1, 0, 20, 1, false, 5, true },
    { "85 %, with sound ahead", 120, 48000, 1024, 1, 0.85, 0, 0, 0, false, 0, true },
    { "large pieces, with sound ahead", 300, 44100, 4096, 0.9998, 1, 0.005, 20, 0.3, false, 0, true },
};
int sBad;
unsigned sSeed = 1;
double Chance() { sSeed = sSeed * 1103515245u + 12345u; return (sSeed >> 16 & 0x7FFF) / 32768.0; }

struct Tone {
    double phase = 0;
    void Make(short (*pairs)[2], bool silent)
    {
        for (int i = 0; i < 160; i++) {
            pairs[i][0] = pairs[i][1] = silent ? 0 : (short)lrint(16000 * sin(phase));
            phase += 2 * M_PI * 440 / SoundQueue::kPairsPerSecond;
        }
    }
    void Put(SoundQueue& queue, bool silent)
    {
        short pairs[160][2];
        Make(pairs, silent);
        queue.Put(pairs, 160);
    }
};
Tone *sOfGame, sAhead;
bool Lend(bool anew, short (*pairs)[2])
{
    if (anew) sAhead = *sOfGame;
    sAhead.Make(pairs, false);
    return true;
}
const float kMostJump = 16000 / 32768.0f * 2 * M_PI * 440 / SoundQueue::kPairsPerSecond * 1.1f + 1.0f / 160;

struct Ear {
    float last = 0, jump = 0;
    std::vector<float> heard;
    void Take(SoundQueue& queue, int count)
    {
        std::vector<float> pairs(count * 2);
        queue.Take((float (*)[2])pairs.data(), count);
        for (int i = 0; i < count; i++) {
            jump = std::max(jump, fabsf(pairs[i * 2] - last));
            last = pairs[i * 2];
            heard.push_back(last);
        }
    }
};

void Check(bool good, const char* name, const char* what)
{
    if (good) return;
    printf("BAD  %s: %s\n", name, what);
    sBad++;
}

// The largest distance from 440 Hz in cents, over stretches of 50 ms that have the tone from end to end. The device hears `rate` pairs a second.
double MostOff(const std::vector<float>& heard)
{
    const size_t kLength = SoundQueue::kPairsPerSecond / 20;
    const double turn = 2 * M_PI * 440 / SoundQueue::kPairsPerSecond;
    double most = 0;
    std::complex<double> before = 0;
    for (size_t at = 0; at + kLength <= heard.size(); at += kLength) {
        std::complex<double> now = 0;
        double loud = 0;
        for (size_t i = at; i < at + kLength; i++) { now += (double)heard[i] * std::polar(1.0, -turn * i); loud += heard[i] * heard[i]; }
        const bool whole = loud > 0.98 * kLength * 16000.0 * 16000 / 32768 / 32768 / 2;
        if (whole && before != 0.0) most = std::max(most, fabs(1200 * log2(1 + std::arg(now / before) / (turn * kLength))));
        before = whole ? now : 0;
    }
    return most;
}

void Run(const Case& c)
{
    static SoundQueue queue;
    Tone tone;
    Ear ear;
    sOfGame = &tone;
    queue.Lend(c.lends ? Lend : nullptr);
    queue.Start(c.piece / c.rate);
    const double retrace = 1 / 59.94 / c.gameSpeed, piece = c.piece / c.rate * c.clock;
    double due = 0, start = 0, nextRetrace = retrace, nextPiece = 0.003, stall = c.stallEvery ? c.stallEvery : 1e9, rest = 0, slowest = 9, fastest = 0, waiting = 0, lost = 0;
    long long number = 1;
    int measured = 0;
    while (std::min(nextRetrace, nextPiece) < c.seconds) {
        if (nextRetrace <= nextPiece) {
            if (lost > 0) queue.GiveUp(lost);
            lost = 0;
            for (due += 16.6833 / 5; due >= 1; due--) tone.Put(queue, c.silent);
            double at = start + ++number * retrace, came = std::max(at + c.jitter * Chance(), nextRetrace);
            if (came > stall) {
                came += c.stall;
                stall += c.stallEvery;
                if (c.lends && c.stall > 0.25) { start += c.stall - 0.1; lost = c.stall - 0.1; }      // so much is not made good (beat.h)
            }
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
    const double off = c.silent ? 0 : MostOff(ear.heard);
    printf("%-32s %d gaps, %.2f s ahead, speed %.4f to %.4f, %d doubled, %d cut, %.1f cents off, %+.1f ms from an aim of %.0f ms, largest jump %.3f\n", c.name, n.gaps, n.ahead, slowest, fastest, n.doubled, n.cut, off, waiting,
        n.aim * 1000, ear.jump);
    Check(n.gaps == c.gaps, c.name, "another number of gaps than expected");
    Check(slowest >= 1 - SoundQueue::kMostOff - 1e-9 && fastest <= 1 + SoundQueue::kMostOff + 1e-9, c.name, "the speed left its limits");
    Check(off < 5, c.name, "another pitch");
    Check(fabs(c.clock - 1) > 0.002 || c.gameSpeed != 1 || c.stall || c.jitter > 0.02 || n.doubled + n.cut <= 1, c.name, "joints that were not needed");
    Check(ear.jump <= kMostJump, c.name, "a click");
    Check(n.dropped == 0, c.name, "sound was left out");
    Check(c.gameSpeed != 1 || c.stall || c.jitter > 0.02 || fabs(waiting) < 25, c.name, "the amount that waits is not near its aim");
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
