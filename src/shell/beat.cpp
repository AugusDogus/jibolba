#include "beat.h"
#include <algorithm>
#include <math.h>
#include <stdlib.h>

namespace {
constexpr long long kMillisecond = Beat::kMillisecond, kSecond = Beat::kSecond, kRetrace = Beat::kRetrace;

constexpr long long kLate = 5 * kMillisecond;

constexpr long long kFirstDelay = 16 * kMillisecond, kDelayStep = 4 * kMillisecond, kLeastDelay = 12 * kMillisecond;
constexpr long long kMostDelay = 24 * kMillisecond;     // with more the first thread would have to wait for a place for the next picture until its retrace is due
constexpr long long kReserve = 3 * kMillisecond / 2;    // between the moment when a picture is ready and its time
constexpr int kWindow = 240, kMostTooLate = kWindow / 20, kFewTooLate = kWindow / 100;
constexpr int kCalm = 8, kMostCalm = 64;                // windows of four seconds before the delay becomes shorter

constexpr double kMostWork = 0.85;                      // of a retrace: there are two pictures to draw in two of them
constexpr double kForget = 0.97, kTooMany = 6;          // a fifth of the pictures in between for a second or two
constexpr int kOneStop = 2, kNoStop = 12;               // so many in a row count for one stop of the computer; more than the second are no stop any more
constexpr long long kFirstWait = 4 * kSecond, kMostWait = 32 * kSecond, kSoon = 30 * kSecond;

constexpr double kNearlyTheRate = 0.005;                // 60 or 59.94 or 60.05, and 2 to 8 times that
constexpr double kBefore = 0.9;                         // of a period, or this time: from handing over a picture to the refresh. Desktops take the last one some milliseconds before that,
constexpr long long kMostBefore = 12 * kMillisecond;    // and a picture is never too early, but now and then late
constexpr long long kMostCorrection = 25000;            // of a retrace: a seventh of a percent, which the sound can follow unheard
constexpr int kGiveUp = 3000, kTryAgain = 30000;        // pictures: a screen that is never where it is looked for follows the pictures, or something else is wrong
}

void Beat::Start(long long now, long long retrace)
{
    *this = Beat();
    from_ = now;
    first_ = retrace;
    came_ = before_ = now - kRetrace;
    step_ = kRetrace;
    delay_ = kFirstDelay;
    work_ = 5 * kMillisecond;
    calmNeeded_ = kCalm;
    wait_ = kFirstWait;
    back_ = now - kSoon;
    counts_.sixty = true;
}

long long Beat::TimeOf(long long retrace) const { return from_ + (retrace - first_) * step_; }

long long Beat::Next(long long retrace, long long now)
{
    long long late = now - TimeOf(retrace);
    counts_.latest = std::max(counts_.latest, late);
    counts_.late += late > kLate;
    if (late > kMostLate) {
        late -= kMostAfterStop;
        from_ += late;
        counts_.lost += late;
        counts_.stops++;
    }
    const long long at = std::max(TimeOf(retrace), before_ + step_);
    before_ = came_;
    came_ = std::max(at, now);
    return at;
}

bool Beat::ShowsBetween(long long retrace, long long now, int waiting)
{
    const bool good = waiting < 2 && work_ < step_ * kMostWork && now + work_ <= TimeOf(retrace) + delay_ + step_ / 2;
    misses_ *= kForget;
    inRow_ = good ? 0 : inRow_ + 1;
    if (counts_.sixty) {
        if (good) return true;
        counts_.leftOut++;
        misses_ += inRow_ <= kOneStop || inRow_ > kNoStop;
        if (misses_ < kTooMany) return false;
        wait_ = now - back_ < kSoon ? std::min(wait_ * 2, kMostWait) : kFirstWait;
        until_ = now + wait_;
        asked_ = good_ = 0;
        counts_.sixty = false;
        counts_.changes++;
        return false;
    }
    counts_.at30 += 2;
    asked_++;
    good_ += good;
    if (now < until_) return false;
    if (good_ < asked_ * 0.95) {
        until_ = now + kFirstWait;
        asked_ = good_ = 0;
        return false;
    }
    counts_.sixty = true;
    misses_ = 0;
    back_ = now;
    return good;
}

// The retraces move and the pictures stay where they are.
void Beat::ChangeDelay(long long by)
{
    delay_ += by;
    from_ -= by;
}

void Beat::Ready(long long needed, long long work)
{
    if (work >= 0) work_ = std::clamp(work_ + (work > work_ ? 50000 : -50000), 0ll, 2 * kRetrace);    // goes to the middle one of the last hundred
    needed += kReserve;
    tooLate_ += needed > delay_;
    tooLateSooner_ += needed > delay_ - kDelayStep;
    if (++pictures_ < kWindow) return;
    if (tooLate_ > kMostTooLate && delay_ < kMostDelay) {
        ChangeDelay(kDelayStep);
        calmNeeded_ = std::min(calmNeeded_ * 2, kMostCalm);
        calm_ = 0;
    }
    else if (tooLateSooner_ > kFewTooLate) calm_ = 0;
    else if (++calm_ >= calmNeeded_ && delay_ > kLeastDelay) {
        ChangeDelay(-kDelayStep);
        calm_ = 0;
    }
    pictures_ = tooLate_ = tooLateSooner_ = 0;
}

void Beat::ChangeStep(long long retrace, long long step)
{
    from_ = TimeOf(retrace);
    first_ = retrace;
    step_ = step;
}

void Beat::Refreshed(long long retrace, long long time, long long period)
{
    const long long times = period > 0 ? llround((double)kRetrace / period) : 0;
    if (times < 1 || times > 8 || fabs((double)times * period / kRetrace - 1) > kNearlyTheRate || away_ > kGiveUp) {
        if (period_) ChangeStep(retrace, kRetrace);
        period_ = 0;
        away_ = away_ > kTryAgain ? 0 : away_ + 1;
        return;
    }
    period_ = period;
    long long off = (TimeOf(retrace) + delay_ - (time - std::min((long long)(period * kBefore), kMostBefore))) % period;       // so much too late
    if (off < 0) off += period;
    if (off >= period / 2) off -= period;
    away_ = llabs(off) < period / 8 ? 0 : away_ + 1;
    ChangeStep(retrace, times * period + std::clamp(-off / 64, -kMostCorrection, kMostCorrection));
}
