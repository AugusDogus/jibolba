#pragma once
// The plan of pace.h: when each retrace and each picture is due, what is left out when the computer is late, and what time is given up. It is told the time and never
// asks for it, so tests/shell/beat_test.cpp can play it with every kind of computer. All times are in nanoseconds.
//
// - A retrace that is late is made good: the next ones come at up to twice their speed until the game is where it should be. After a real stop of more than kMostLate, for
//   instance while a level is read, only kMostAfterStop of it is, and the rest is time that did not pass.
// - A picture is shown `Delay` after its retrace. That is always the same for minutes: equal steps of the game must be seen at equal times. If too many pictures come too
//   late, it becomes a little longer, and shorter again when it has not been needed for long.
// - With 60 pictures a second, one in between is left out if it would come too late. If that happens too often, there are 30 for some seconds: 30 even ones look better than
//   something between 30 and 60. Who falls back soon has to wait longer the next time.
// - If the screen has nearly the rate of the console, the retraces follow it, a thousandth faster, and the pictures are due at that moment between two refreshes that leaves
//   the most room on both sides. Otherwise one picture would be shown twice every 17 seconds, and many for some seconds around that.
#include "sdk/os_time.h"

class Beat {
public:
    static constexpr long long kSecond = 1000000000, kMillisecond = 1000000;
    static constexpr long long kRetrace = kTicksPerRetrace * kSecond / kTicksPerSecond;
    static constexpr long long kMostLate = kSecond / 4, kMostAfterStop = 6 * kRetrace;

    void Start(long long now, long long retrace);       // this retrace is now
    long long TimeOf(long long retrace) const;
    long long Delay() const { return delay_; }

    // The game has nothing more to do before this retrace, the next one: when it may come.
    long long Next(long long retrace, long long now);
    void Rested(long long time) { from_ += time; came_ += time; before_ += time; }       // so long nobody could see the game

    // The game has drawn the picture that began at this retrace, and one in between could be shown before it. `waiting` older ones are not on the screen yet.
    bool ShowsBetween(long long retrace, long long now, int waiting);
    // A picture was ready so long after the retrace that Delay counts from. `work`: from handing it over until then, if no other one was before it; else -1.
    void Ready(long long needed, long long work);

    // The screen has shown a picture at this time, and can show another one every `period`; 0: whenever there is one.
    void Refreshed(long long retrace, long long time, long long period);
    bool FollowsScreen() const { return period_; }

    struct Counts {
        long long lost;         // time that was given up
        int stops;              // so often
        int late;               // retraces that came more than 5 ms late
        long long latest;       // the worst since the last ReadAnew
        int leftOut;            // pictures in between, while there were 60
        int changes;            // from 60 to 30
        bool sixty;             // now
        long long at30;         // retraces with 30
    };
    Counts Read() const { return counts_; }
    Counts ReadAnew() { Counts now = counts_; counts_.latest = 0; return now; }

private:
    void ChangeStep(long long retrace, long long step);
    void ChangeDelay(long long by);

    long long from_, first_;            // the time of one retrace, and which one it is
    long long step_;                    // between two
    long long came_, before_;           // when the last two came
    long long delay_, work_;
    int pictures_, tooLate_, tooLateSooner_, calm_, calmNeeded_;        // for the delay
    double misses_;                     // pictures in between that were lately left out
    int inRow_;                         // of them, without one that was in time
    long long until_, wait_, back_;     // 30 pictures until then; for so long the next time; since when there are 60 again
    int asked_, good_;                  // while there are 30: how often one in between would have been in time
    long long period_;                  // of the screen that is followed, or 0
    int away_;                          // pictures since the retraces were where the screen wants them
    Counts counts_;
};
