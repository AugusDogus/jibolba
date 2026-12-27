#pragma once
// The sound device of the host: plays what the game makes, by the device's own clock (sound_queue.h). The game does not notice whether there is one.
#include "sound_queue.h"

union SDL_Event;

namespace sound {
// The device that the system uses for everything; it follows when the player chooses another one. false: there is none. The game goes on in silence, and a device
// that is plugged in later is opened then.
bool Open(const char* driver = nullptr);                // of SDL, for tests; else SDL chooses
void Close();
void Play(const short (*pairs)[2], int count);          // for Ai__AddSink. Does nothing without a device
void Rest(bool on);                                     // while the game is stopped on purpose, for instance behind a hidden window
void OnEvent(const SDL_Event& event);                   // every event of the window goes here
SoundQueue::Counts Read();
}
