#include "sound_device.h"
#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_timer.h>
#include <algorithm>
#include <stdio.h>

namespace {
enum { kPiece = 256, kInAdvance = SoundQueue::kPairsPerSecond / 200 };     // pairs. In advance: a change of the speed may need a few more than SDL has asked for

SoundQueue sQueue;
SDL_AudioStream* sStream;
bool sWanted;               // between Open and Close

// SDL's thread: the device needs `total` bytes. SDL turns 32,000 pairs a second into the device's rate, a little more or less as the queue wants it.
void SDLCALL Feed(void*, SDL_AudioStream* stream, int, int total)
{
    float pairs[kPiece][2];
    const int size = sizeof(pairs[0]);
    int missing = total / size + kInAdvance - SDL_GetAudioStreamQueued(stream) / size;
    if (missing <= 0) return;
    SDL_SetAudioStreamFrequencyRatio(stream, (float)sQueue.Speed((double)missing / SoundQueue::kPairsPerSecond));
    for (; missing > 0; missing -= kPiece) {
        const int count = std::min<int>(missing, kPiece);
        sQueue.Take(pairs, count);
        SDL_PutAudioStreamData(stream, pairs, count * size);
    }
}

bool OpenDevice()
{
    const SDL_AudioSpec game = { SDL_AUDIO_F32, 2, SoundQueue::kPairsPerSecond };
    sStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &game, Feed, 0);
    if (!sStream) return false;
    const SDL_AudioDeviceID id = SDL_GetAudioStreamDevice(sStream);
    SDL_AudioSpec device;
    int piece;
    if (!SDL_GetAudioDeviceFormat(id, &device, &piece) || device.freq <= 0 || piece <= 0) {
        device.freq = 48000;
        piece = 1024;
    }
    sQueue.Start((double)piece / device.freq);
    printf("Sound: %s, %d a second, %d at a time\n", SDL_GetAudioDeviceName(id), device.freq, piece);
    SDL_ResumeAudioStreamDevice(sStream);       // it was opened silent
    return true;
}
}

namespace sound {

bool Open(const char* driver)
{
    if (sWanted) return sStream;
    if (driver) SDL_SetHint(SDL_HINT_AUDIO_DRIVER, driver);
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        fprintf(stderr, "The game has no sound, because the system's sound could not be started: %s\n", SDL_GetError());
        return false;
    }
    sWanted = true;
    if (OpenDevice()) return true;
    fprintf(stderr, "The game has no sound, because no sound device could be opened: %s. It begins when one is plugged in.\n", SDL_GetError());
    return false;
}

void Close()
{
    if (!sWanted) return;
    sWanted = false;
    if (sStream) Rest(true);
    SDL_DestroyAudioStream(sStream);
    sStream = 0;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

void Play(const short (*pairs)[2], int count) { if (sStream) sQueue.Put(pairs, count); }

void Rest(bool on)
{
    if (!sStream) return;
    if (!on) SDL_ResumeAudioStreamDevice(sStream);
    sQueue.Rest(on);
    if (!on) return;
    SDL_Delay(30);              // so that the device still gets the end of the sound, which fades out
    SDL_PauseAudioStreamDevice(sStream);
}

void OnEvent(const SDL_Event& event) { if (sWanted && !sStream && event.type == SDL_EVENT_AUDIO_DEVICE_ADDED && !event.adevice.recording) OpenDevice(); }

SoundQueue::Counts Read() { return sQueue.Read(); }
}
