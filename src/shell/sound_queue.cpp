#include "sound_queue.h"
#include <algorithm>
#include <math.h>
#include <stdlib.h>

namespace {
constexpr int kRate = SoundQueue::kPairsPerSecond;
constexpr double kReserve = 0.07;           // on top of one piece of the device: a retrace brings 17 ms at once, and on a busy computer it is now and then 40 ms late
constexpr double kMostMore = 0.045;         // on top of that where it was not enough. More, and one would see that the voices are late
constexpr double kMoreAfterGap = 0.02, kMoreWhenLow = 0.01;
constexpr double kLessPerSecond = 0.02 / 300;
constexpr double kShortGap = 0.06;
constexpr double kSettle = 8;               // seconds in which the clock of the device is followed
constexpr double kLow = 0.012, kRatherLow = 0.03;       // with less than this left behind the present piece the sound is made longer
constexpr double kOften = 5;                // seconds: only what happens again so soon is worth a longer delay
constexpr double kNear = 0.02;              // the amount that waits may be off by so much

// A joint: over kBlend pairs the sound goes over to a place kShortest to kLongest pairs away.
constexpr int kBlend = 160, kShortest = 96, kLongest = 416;
constexpr int kShortestWhenLow = 208;
constexpr int kApartWhenLow = kRate / 70, kApartWhenRatherLow = kRate / 25, kApart = kRate / 4, kApartWhenFar = kRate / 10;
constexpr int kMostAgain = 3;               // joints that make it longer while the game brings nothing: more would sound like a buzzer
constexpr float kGoodJoint = 0.8f;

constexpr int kFadeOut = kRate / 200, kFadeIn = kRate / 100;
constexpr int kQuiet = 32;                  // of 32,768
}

void SoundQueue::Start(double piece)
{
    std::lock_guard lock(mutex_);
    in_ = out_ = 0;
    playing_ = resting_ = false;
    gain_ = 0;
    loudness_ = 0;
    late_ = -1;
    piece_ = piece;
    least_ = aim_ = begin_ = std::min(piece + kReserve, 0.4);
    level_ = drift_ = asked_ = 0;
    speed_ = 1;
    blend_ = again_ = untilLook_ = 0;
    sinceJoint_ = kRate;
    sinceLow_ = kOften;
    counts_ = Counts();
    counts_.slowest = counts_.fastest = 1;
}

void SoundQueue::Raise(double by) { aim_ = std::min(aim_ + by, least_ + kMostMore); }

void SoundQueue::Put(const short (*pairs)[2], int count)
{
    std::lock_guard lock(mutex_);
    if (late_ >= 0) {
        if (late_ < kShortGap * kRate) Raise(kMoreAfterGap);      // the computer needs more, if that would have helped
        late_ = -1;
    }
    again_ = 0;
    if (in_ - out_ + count > kRoom / 2) {   // the rest of the room is for what was played, which a joint may play again
        counts_.dropped++;
        return;
    }
    for (int i = 0; i < count; i++, in_++) for (int side = 0; side < 2; side++) pairs_[in_ & (kRoom - 1)][side] = pairs[i][side];
}

double SoundQueue::Speed(double seconds)
{
    std::lock_guard lock(mutex_);
    asked_ = seconds * kRate;
    if (!playing_ || resting_) return speed_ = 1 + drift_;
    aim_ = std::max(least_, aim_ - kLessPerSecond * seconds);
    sinceLow_ += seconds;
    level_ += (Waiting() - level_) * std::min(1.0, seconds / 0.5);
    const double off = std::clamp(level_ - aim_, -kNear, kNear);
    drift_ = std::clamp(drift_ + off * seconds / (4 * kSettle * kSettle), -kMostOff * 2 / 3, kMostOff * 2 / 3);
    speed_ = 1 + std::clamp(drift_ + off / kSettle, -kMostOff, kMostOff);
    counts_.slowest = std::min(counts_.slowest, speed_);
    counts_.fastest = std::max(counts_.fastest, speed_);
    return speed_;
}

// Of kBlend pairs from both places on, 1 is the same but for its loudness.
float SoundQueue::Alike(long long a, long long b) const
{
    float both = 0, ofA = 1, ofB = 1;
    for (int i = 0; i < kBlend; i += 2) {
        const short *p = Pair(a + i), *q = Pair(b + i);
        const float x = p[0] + p[1], y = q[0] + q[1];
        both += x * y;
        ofA += x * x;
        ofB += y * y;
    }
    const float quiet = kBlend / 2 * 4.0f * kQuiet * kQuiet;
    return ofA < quiet && ofB < quiet ? 1 : both / sqrtf(ofA * ofB);
}

// direction 1: leaves something out, -1: plays something again.
bool SoundQueue::Join(int direction, float least, int shortest)
{
    if (in_ - out_ < kBlend + (direction > 0 ? kLongest + kBlend : 0) || (direction < 0 && out_ < kLongest)) return false;
    float best = -1;
    int far = 0;
    for (int by = shortest; by <= kLongest; by += 4) {
        const float alike = Alike(out_, out_ + direction * by);
        if (alike > best) { best = alike; far = by; }
    }
    for (int by = std::max<int>(shortest, far - 3), end = std::min<int>(kLongest, far + 3); by <= end; by++) {
        const float alike = Alike(out_, out_ + direction * by);
        if (alike > best) { best = alike; far = by; }
    }
    if (best < least) return false;
    before_ = out_;
    out_ += direction * far;
    blend_ = kBlend;
    alike_ = std::clamp(best, 0.0f, 1.0f);
    sinceJoint_ = 0;
    level_ -= direction * (double)far / kRate;
    ++(direction > 0 ? counts_.cut : counts_.doubled);
    return true;
}

void SoundQueue::Look()
{
    const double left = Waiting() - std::max(asked_, 0.0) / kRate, off = level_ - aim_;
    if (left < kLow) {
        if (sinceJoint_ < kApartWhenLow || again_ >= kMostAgain || !Join(-1, -1, kShortestWhenLow)) return;
        again_++;
        if (sinceLow_ > 1 && sinceLow_ < kOften) Raise(kMoreWhenLow);
        if (sinceLow_ > 1) sinceLow_ = 0;
        return;
    }
    if (left < kRatherLow) {
        if (sinceJoint_ >= kApartWhenRatherLow) Join(-1, kGoodJoint, kShortest);
        return;
    }
    const int apart = fabs(off) > 0.05 ? kApartWhenFar : kApart;
    if (fabs(off) <= kNear || sinceJoint_ < apart) return;
    if (off < 0) Join(-1, kGoodJoint, kShortest);
    else if (left > kLow + (double)kLongest / kRate) Join(1, kGoodJoint, kShortest);
}

void SoundQueue::Take(float (*pairs)[2], int count)
{
    std::lock_guard lock(mutex_);
    if (!playing_ && !resting_ && in_ > out_ && Waiting() >= begin_) {
        playing_ = true;
        level_ = Waiting();
    }
    for (int i = 0; i < count; i++, asked_--) {
        pairs[i][0] = pairs[i][1] = 0;
        if (late_ >= 0) late_++, counts_.silence += 1.0 / kRate;
        if (!playing_ || (resting_ && gain_ <= 0)) continue;
        if (!resting_ && !blend_ && --untilLook_ <= 0) {
            untilLook_ = 64;
            Look();
        }
        if (in_ == out_) {
            playing_ = false;
            gain_ = 0;
            begin_ = std::min(aim_, piece_ + 0.04);     // no longer silent than it must be. The rest of the aim comes back by and by
            if (loudness_ > kQuiet && !resting_) {
                counts_.gaps++;
                late_ = 0;
            }
            continue;
        }
        const short* pair = Pair(out_++);
        float value[2] = { (float)pair[0], (float)pair[1] };
        if (blend_) {
            const float now = 1 - (float)blend_-- / kBlend, then = 1 - now;
            const float scale = 1 / sqrtf(now * now + then * then + 2 * alike_ * now * then);       // as loud in the middle as before and after
            const short* old = Pair(before_++);
            for (int side = 0; side < 2; side++) value[side] = (value[side] * now + old[side] * then) * scale;
        }
        sinceJoint_++;
        gain_ = resting_ ? gain_ - 1.0f / kFadeOut : std::min({ gain_ + 1.0f / kFadeIn, 1.0f, (float)(in_ - out_) / kFadeOut });
        gain_ = std::max(gain_, 0.0f);
        for (int side = 0; side < 2; side++) pairs[i][side] = value[side] * gain_ / 32768;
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

SoundQueue::Counts SoundQueue::ReadAnew()
{
    Counts now = Read();
    std::lock_guard lock(mutex_);
    counts_.slowest = counts_.fastest = speed_;
    return now;
}
