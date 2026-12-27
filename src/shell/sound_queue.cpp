#include "sound_queue.h"
#include <algorithm>
#include <stdlib.h>

namespace {
constexpr double kReserve = 0.045;          // on top of one piece of the device: a retrace brings 17 ms at once, and pictures are now and then late
constexpr double kMostAim = 0.15;
constexpr double kMoreAfterGap = 0.02;      // the computer needs more, if that would have helped; without gaps it is taken back within ten minutes
constexpr double kLessPerSecond = kMoreAfterGap / 600;
constexpr double kShortGap = 0.06;
constexpr double kSettle = 4;               // seconds in which a wrong amount is made good
constexpr double kMostDrift = 0.01;         // the clocks of computer and device; more is not a clock
constexpr double kMostCorrection = 0.005;   // on top of it, a twelfth of a semitone
constexpr double kLow = 0.025, kMostSlowing = 0.4;  // with less than this left it goes slower: a game that is too slow sounds lower before it breaks off
constexpr double kSpeedChange = 4;          // per second
constexpr int kFadeOut = SoundQueue::kPairsPerSecond / 200, kFadeIn = SoundQueue::kPairsPerSecond / 50;
constexpr int kQuiet = 32;                  // of 32,768

int Peak(const short (*pairs)[2], int count)
{
    int peak = 0;
    for (int i = 0; i < count; i++) peak = std::max({ peak, abs(pairs[i][0]), abs(pairs[i][1]) });
    return peak;
}
}

void SoundQueue::Start(double piece)
{
    std::lock_guard lock(mutex_);
    in_ = out_ = 0;
    playing_ = resting_ = false;
    gain_ = 0;
    loudness_ = 0;
    late_ = -1;
    least_ = aim_ = std::min(piece + kReserve, kMostAim);
    level_ = drift_ = 0;
    speed_ = 1;
    counts_ = Counts();
}

void SoundQueue::Put(const short (*pairs)[2], int count)
{
    std::lock_guard lock(mutex_);
    if (late_ >= 0 && late_ < kShortGap * kPairsPerSecond) aim_ = std::min(aim_ + kMoreAfterGap, kMostAim);
    late_ = -1;
    const bool tooMuch = in_ - out_ + count > kRoom;
    // After a pause of the game more may wait than should. What nobody can hear is the best to leave out.
    if (tooMuch || (playing_ && level_ > aim_ + 0.03 && Waiting() > aim_ + 0.03 && Peak(pairs, count) <= kQuiet)) {
        counts_.dropped += tooMuch;
        return;
    }
    for (int i = 0; i < count; i++, in_++) for (int side = 0; side < 2; side++) pairs_[in_ % kRoom][side] = pairs[i][side];
}

double SoundQueue::Speed(double seconds)
{
    std::lock_guard lock(mutex_);
    if (!playing_ || resting_) return speed_ = 1 + drift_;
    const double waiting = Waiting(), left = waiting - seconds * speed_;
    aim_ = std::max(least_, aim_ - kLessPerSecond * seconds);
    level_ += (waiting - level_) * std::min(1.0, seconds / 0.5);
    const double off = level_ - aim_;
    drift_ = std::clamp(drift_ + std::clamp(off, -0.04, 0.04) * seconds / (4 * kSettle * kSettle), -kMostDrift, kMostDrift);
    double speed = 1 + drift_ + std::clamp(off / kSettle, -kMostCorrection, kMostCorrection);
    const double low = kLow + (aim_ - least_);      // earlier where gaps have shown that the game is often late
    if (left < low) speed -= kMostSlowing * (1 - std::max(left, 0.0) / low);
    return speed_ = std::clamp(speed, speed_ - kSpeedChange * seconds, speed_ + kSpeedChange * seconds);
}

void SoundQueue::Take(float (*pairs)[2], int count)
{
    std::lock_guard lock(mutex_);
    if (!playing_ && !resting_ && Waiting() >= aim_) {
        playing_ = true;
        level_ = Waiting();
    }
    for (int i = 0; i < count; i++) {
        pairs[i][0] = pairs[i][1] = 0;
        if (late_ >= 0) late_++;
        if (!playing_ || (resting_ && gain_ <= 0)) continue;
        if (in_ == out_) {
            playing_ = false;
            gain_ = 0;
            if (loudness_ > kQuiet && !resting_) {
                counts_.gaps++;
                late_ = 0;
            }
            continue;
        }
        const short* pair = pairs_[out_++ % kRoom];
        gain_ = resting_ ? gain_ - 1.0f / kFadeOut : std::min({ gain_ + 1.0f / kFadeIn, 1.0f, (float)(in_ - out_) / kFadeOut });
        gain_ = std::max(gain_, 0.0f);
        for (int side = 0; side < 2; side++) pairs[i][side] = pair[side] * gain_ / 32768;
        loudness_ = std::max({ loudness_ - loudness_ / 256 - 1, abs(pair[0]), abs(pair[1]) });
        counts_.played++;
    }
}

void SoundQueue::Rest(bool on)
{
    std::lock_guard lock(mutex_);
    resting_ = on;
}

SoundQueue::Counts SoundQueue::Read()
{
    std::lock_guard lock(mutex_);
    Counts now = counts_;
    now.waiting = Waiting();
    now.aim = aim_;
    now.speed = speed_;
    return now;
}
