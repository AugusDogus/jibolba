#pragma once
// Between the game and the sound device. The game makes sound in step with its pictures, by the computer's clock; the device plays it by a clock of its own, in
// pieces of its own size, and neither may wait for the other. So a little sound always waits here.
//
// Nothing here changes the pitch so that one could hear it. The clocks of computer and device differ by less than 0.1 %, and by at most 0.3 % the sound is played faster
// or slower. If the game is late, or has made good for a delay, the sound is made longer or shorter without that: about a hundredth of a second is played twice or left
// out, blended at a place where the sound repeats itself, as every tone does. Only when nothing is left at all it fades out, and in again as soon as there is some.
//
// If the game stands still, it can lend its sound ahead (sdk/sound_ahead.h): what one would hear next if nothing new happened. Up to kMostAhead of that is played, so the sound
// goes on although the picture stops. When the game is back and makes good for the time, its ticks for what was played already are left out, and the first one behind that is blended
// with the end of what was lent.
#include <mutex>

class SoundQueue {
public:
    static constexpr int kPairsPerSecond = 32000;
    static constexpr double kMostOff = 0.003;           // of the speed from 1, a twentieth of a semitone
    static constexpr double kMostAhead = 0.6;           // seconds; the last of them fade out
    enum { kTick = 160 };                               // pairs that the game makes at a time

    typedef bool (*Ahead)(bool anew, short (*pairs)[2]);        // the next kTick pairs, `anew` behind the last ones of the game; false: there are none
    void Lend(Ahead ahead) { ahead_ = ahead; }          // before Start
    void GiveUp(double seconds);                        // the game will not make good for so much of its delay

    void Start(double piece);                           // empty again; the device takes about `piece` seconds at a time
    void Put(const short (*pairs)[2], int count);       // from the game: 32,000 pairs a second, left and right
    double Speed(double seconds);                       // from the device before each Take: how fast the next `seconds` have to be played, 1 is as the game made them
    void Take(float (*pairs)[2], int count);            // from the device: always gives all of them, silence if there is nothing
    void Rest(bool on);                                 // the game is stopped on purpose: fades out, keeps what is waiting, and fades in again

    struct Counts {
        long long played;       // pairs of the game
        int gaps;               // so often the sound broke off because the game was late. Not counted when it was silent anyway
        int doubled, cut;       // short pieces that were played twice, or left out
        int dropped;            // ticks left out because far too much was waiting
        double silence;         // seconds, of all gaps
        int bridged;            // so often the sound went on without the game
        double ahead;           // seconds, of all these
        double waiting, aim;    // seconds that wait now, and that shall wait
        double speed, slowest, fastest;     // the last two since the last ReadAnew
    };
    Counts Read();
    Counts ReadAnew();

private:
    enum { kRoom = 32768 };     // pairs, a second

    std::mutex mutex_;
    short pairs_[kRoom][2];
    long long in_, out_;        // pairs since Start
    bool playing_, resting_;
    float gain_;
    int late_;                  // pairs of silence since the last gap, -1 after the game has gone on
    int loudness_;              // of the last pairs that were played, falls off slowly
    double piece_, least_, aim_, begin_, level_, drift_, speed_;
    double asked_;              // pairs that the device still takes of what Speed was told
    long long before_;          // the place from which a joint blends over to out_
    int blend_;                 // pairs of the joint that are left
    Ahead ahead_ = nullptr;
    long long lent_;            // pairs that were played, or wait here, and that the game has not made yet
    long long lentInRow_;       // since the game's last tick
    int sincePut_;              // pairs played since then
    int back_, mostBack_;       // pairs of the game that were left out since it is back, and so many may be
    bool breaksOff_;            // it was not silent when the end of what may be lent faded out
    bool fades_;                // its end is reached, and nothing of the game has come since
    long long fadeFrom_, fadeUntil_;    // where that lies
    bool returns_;              // the next tick of the game follows something that was lent
    float alike_;               // how much both sides of it are alike, 0 to 1
    int sinceJoint_, untilLook_, again_;
    double sinceLow_;           // seconds
    Counts counts_;

    double Waiting() const { return (double)(in_ - out_) / kPairsPerSecond; }
    const short* Pair(long long at) const { return pairs_[at & (kRoom - 1)]; }
    float Alike(long long a, long long b) const;
    bool Join(int direction, float least, int shortest);
    void Look();
    bool Borrow();
    void Append(const short (*pairs)[2], int count);
    void Return(const short (*pairs)[2]);
    void Raise(double by);
};
