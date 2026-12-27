#pragma once
// Between the game and the sound device. The game makes sound in step with its pictures, by the computer's clock; the device plays it by a clock of its own, in
// pieces of its own size, and neither may wait for the other. So a little sound always waits here, and it is played so slightly faster or slower that the amount
// stays the same. If the game stands still for too long, what is left fades out, and the sound fades in again when enough is waiting.
#include <mutex>

class SoundQueue {
public:
    static constexpr int kPairsPerSecond = 32000;

    void Start(double piece);                           // empty again; the device takes about `piece` seconds at a time
    void Put(const short (*pairs)[2], int count);       // from the game: 32,000 pairs a second, left and right
    double Speed(double seconds);                       // from the device before each Take: how fast the next `seconds` have to be played, 1 is as the game made them
    void Take(float (*pairs)[2], int count);            // from the device: always gives all of them, silence if there is nothing
    void Rest(bool on);                                 // the game is stopped on purpose: fades out, keeps what is waiting, and fades in again

    struct Counts {
        long long played;       // pairs of the game
        int gaps;               // so often the sound broke off because the game was late. Not counted when it was silent anyway
        int dropped;            // ticks left out because far too much was waiting
        double waiting, aim;    // seconds that wait now, and that shall wait
        double speed;
    };
    Counts Read();

private:
    enum { kRoom = 16384 };     // pairs, half a second

    std::mutex mutex_;
    short pairs_[kRoom][2];
    long long in_, out_;        // pairs since Start
    bool playing_, resting_;
    float gain_;
    int late_;                  // pairs of silence since the last gap, -1 after the game has gone on
    int loudness_;              // of the last pairs that were played, falls off slowly
    double least_, aim_, level_, drift_, speed_;
    Counts counts_;

    double Waiting() const { return (double)(in_ - out_) / kPairsPerSecond; }
};
