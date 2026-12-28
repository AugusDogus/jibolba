#pragma once
// The sound device of the host: plays what the game makes, by the device's own clock (sound_queue.h). The game does not notice whether there is one.
#include "sound_queue.h"

union SDL_Event;

namespace sound {
// The device that the system uses for everything; it follows when the player chooses another one. false: there is none. The game goes on in silence, and a device
// that is plugged in later is opened then.
void Lend(SoundQueue::Ahead ahead);                     // what goes on while the game stands still (sound_queue.h); before Open
bool Open(const char* driver = nullptr);                // of SDL, for tests; else SDL chooses
bool OpenTest(const char* file);                        // in its place a device of our own with an exact clock, for tests: `file` gets what it plays (raw, 16 bits, 44,100 pairs a second), and
                                                        // file.txt a line for each 1,024 pairs: time in ms, seconds that wait, speed, gaps, pieces doubled and cut, pairs of the game
void Close();
void Play(const short (*pairs)[2], int count);          // for Ai__AddSink. Does nothing without a device
void GiveUp(double seconds);                            // the game was late, and will not make good for so much of it
void Rest(bool on);                                     // while the game is stopped on purpose, for instance behind a hidden window
void OnEvent(const SDL_Event& event);                   // every event of the window goes here
SoundQueue::Counts Read();
SoundQueue::Counts ReadAnew();
}
