#include "ax_mixer.h"
#include "ar.h"

namespace {
int Clamp(int value, int low, int high) { return value < low ? low : value > high ? high : value; }

// The next sample of the voice. Behind the end of one that does not loop: 0, and the voice stops.
int NextSample(MixerVoice& v)
{
    if (!v.running) return 0;
    VoicePlace& p = v.place;
    DecoderState& s = v.decoder.state;
    const bool atHead = (p.current & 15) < 2;
    if (atHead) p.current = (p.current & ~15u) + 2;
    if (p.current / 2 >= kAramSize) {
        v.running = false;
        return 0;
    }
    if (atHead) s.head = gAram[p.current / 2 - 1];
    const int byte = gAram[p.current / 2];
    int nibble = p.current & 1 ? byte & 15 : byte >> 4;
    if (nibble >= 8) nibble -= 16;
    const S16* coefs = v.decoder.coefs[s.head >> 4 & 7];
    const long long sum = ((long long)nibble << (s.head & 15) << 11) + 1024 + coefs[0] * s.last + (long long)coefs[1] * s.beforeLast;
    const int sample = Clamp((int)(sum >> 11), -32768, 32767);
    s.beforeLast = s.last;
    s.last = sample;
    if (p.current != p.end) {
        p.current++;
    } else if (p.loops) {
        p.current = p.loop;
        if (v.streamed && !gSoundAsReference) s.head = v.atLoop.head;
        else s = v.atLoop;
    } else {
        v.running = false;
    }
    return sample;
}
}

void Mixer__AddVoice(MixerVoice& v, BusSamples& buses)
{
    VoiceSource& source = v.source;
    Ramp& volume = v.volumes.voice;
    bool heard[kBusCount];                  // the console decides it by the volume at the start of the tick
    for (int b = 0; b < kBusCount; b++) {
        heard[b] = v.volumes.buses[b].now != 0;
        v.last[b] = 0;
    }
    for (int i = 0; i < kTickPairs; i++) {
        int sample = source.older + (int)((long long)(source.newer - source.older) * source.fraction >> 16);
        sample = sample * Clamp(volume.now, 0, 0x8000) >> 15;
        volume.now += volume.step;
        for (int b = 0; b < kBusCount; b++) {
            Ramp& bus = v.volumes.buses[b];
            bus.now += bus.step;
            if (!heard[b]) continue;
            v.last[b] = (int)((long long)sample * Clamp(bus.now, 0, 0xFFFF) >> 15);
            buses[b][i] += v.last[b];
        }
        for (source.fraction += source.ratio; source.fraction >= 0x10000; source.fraction -= 0x10000) {
            source.older = source.newer;
            source.newer = NextSample(v);
        }
        if (!v.running && source.older == 0 && source.newer == 0) {
            for (int& last : v.last) last = 0;
            break;
        }
    }
    volume.now = Clamp(volume.now, 0, 0xFFFF);
    for (Ramp& bus : v.volumes.buses) bus.now = Clamp(bus.now, 0, 0xFFFF);
}
