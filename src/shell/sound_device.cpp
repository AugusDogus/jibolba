#include "sound_device.h"
#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_timer.h>
#include "sdk/host_clock.h"
#include <algorithm>
#include <atomic>
#include <stdio.h>
#include <string>
#include <thread>
#include <vector>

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

// For tests: a device that nobody hears. It takes 1,024 pairs at a time, 44,100 a second by the computer's clock.
FILE *sHeard, *sTimes;
std::thread sTestDevice;
std::atomic<bool> sTestEnds;
void PlayTest()
{
    enum { kRate = 44100, kPairs = 1024 };
    std::vector<short> pairs(kPairs * 2);
    long long next = host_clock::Now();
    for (long long i = 0; !sTestEnds; i++) {
        host_clock::SleepAbout(next + i * kPairs * 1000000000 / kRate);
        const int got = SDL_GetAudioStreamData(sStream, pairs.data(), kPairs * 4);
        std::fill(pairs.begin() + std::max(got, 0) / 2, pairs.end(), 0);
        fwrite(pairs.data(), 4, kPairs, sHeard);
        const SoundQueue::Counts c = sQueue.Read();
        fprintf(sTimes, "%.3f %.5f %.5f %d %d %d %lld\n", host_clock::Now() / 1e6, c.waiting, c.speed, c.gaps, c.doubled, c.cut, c.played);
    }
}
bool OpenTest()
{
    const SDL_AudioSpec game = { SDL_AUDIO_F32, 2, SoundQueue::kPairsPerSecond }, device = { SDL_AUDIO_S16, 2, 44100 };
    sStream = SDL_CreateAudioStream(&game, &device);
    if (!sStream || !SDL_SetAudioStreamGetCallback(sStream, Feed, 0)) return false;
    sQueue.Start(1024 / 44100.0);
    sTestDevice = std::thread(PlayTest);
    return true;
}

bool OpenDevice()
{
    if (sTimes) return OpenTest();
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

bool OpenTest(const char* file)
{
    sHeard = fopen(file, "wb");
    sTimes = fopen((file + std::string(".txt")).c_str(), "w");
    return sHeard && sTimes && Open("dummy");
}

void Close()
{
    if (!sWanted) return;
    sWanted = false;
    if (sTestDevice.joinable()) {
        sTestEnds = true;
        sTestDevice.join();
        fclose(sHeard);
        fclose(sTimes);
    }
    else if (sStream) Rest(true);
    SDL_DestroyAudioStream(sStream);
    sStream = 0;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

void Lend(SoundQueue::Ahead ahead) { sQueue.Lend(ahead); }
void Play(const short (*pairs)[2], int count) { if (sStream) sQueue.Put(pairs, count); }
void GiveUp(double seconds) { if (sStream) sQueue.GiveUp(seconds); }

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
SoundQueue::Counts ReadAnew() { return sQueue.ReadAnew(); }
}
