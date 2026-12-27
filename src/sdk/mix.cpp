// MIX, the volumes of the voices in 0.1 dB. Written for this port, after the behaviour of the console's; it has what the game uses: one volume, the send to
// the reverb, and left and right.
// A new volume is reached within one tick, sample by sample, and stands from the next tick on.
#include "ax.h"
#include "game/functions.h"
#include "game/sound.h"
#include <math.h>

namespace {
enum { kSilence = -904, kLoudest = 60, kPanRight = 127, kModeMono = 0 };

struct Level {
    int now, next;
    bool IsMoving() const { return now != next; }
    Ramp Take() const { return { now, (next - now) / kTickPairs }; }
};
struct Channel {
    _AXVPB* voice;                  // 0: nobody uses it
    int input, reverb, pan;
    bool newInput, newBuses;        // not yet in the levels
    Level volume, buses[kBusCount];
};
Channel sChannels[kVoiceCount];
int sMode = 1;
int sFactors[kLoudest - kSilence + 1];      // for each volume, 0x8000 is a factor of 1
int sPans[kPanRight + 1];                   // volume of the left side for each pan; the right side has it the other way round

// The two tables are the console's to the last digit (tests/sound/sound_test.cpp has their sums).
void MakeTables()
{
    for (int db = kSilence; db <= kLoudest; db++) sFactors[db - kSilence] = (int)(32768.0 * pow(10.0, db / 200.0));
    sFactors[0 - kSilence] = 0x7FFF;
    sFactors[0] = 0;
    for (int pan = 0; pan < kPanRight; pan++) sPans[pan] = (int)floor(100.0 * log10(1.0 - pan / 127.0) + 0.5);
    sPans[kPanRight] = kSilence;
}

int Factor(int db) { return sFactors[(db < kSilence ? kSilence : db > kLoudest ? kLoudest : db) - kSilence]; }

Channel& Of(_AXVPB* voice) { return sChannels[Voice__Index(voice)]; }

void SetNextBuses(Channel& c)
{
    const int left = sMode == kModeMono ? 0 : sPans[c.pan], right = sMode == kModeMono ? 0 : sPans[kPanRight - c.pan];
    c.buses[kBusLeft].next = Factor(left);
    c.buses[kBusRight].next = Factor(right);
    c.buses[kBusReverbLeft].next = Factor(c.reverb + left);
    c.buses[kBusReverbRight].next = Factor(c.reverb + right);
}
void Arrive(Channel& c)
{
    c.volume.now = c.volume.next;
    for (Level& bus : c.buses) bus.now = bus.next;
}
void Send(const Channel& c)
{
    VoiceVolumes volumes;
    volumes.voice = c.volume.Take();
    for (int b = 0; b < kBusCount; b++) volumes.buses[b] = c.buses[b].Take();
    Voice__SetVolumes(c.voice, volumes);
}
bool IsMoving(const Channel& c)
{
    for (const Level& bus : c.buses) if (bus.IsMoving()) return true;
    return c.volume.IsMoving();
}
int ClampPan(int pan) { return pan < 0 ? 0 : pan > kPanRight ? kPanRight : pan; }
}

extern "C" {
void MIXInit() { MakeTables(); }
void MIXSetSoundMode(int mode) { sMode = mode; }        // for the volumes that are set from now on

void MIXInitChannel(_AXVPB* voice, int mode, int input, int auxA, int auxB, int pan, int span, int fader)
{
    if (mode > 1 || auxB > kSilence || span != 127 || fader != 0) Sound__Stop("MIXInitChannel: there is no auxiliary bus B, no surround sound and no fader.");
    Channel& c = Of(voice);
    c = Channel();
    c.voice = voice;
    c.input = input;
    c.reverb = auxA;
    c.pan = ClampPan(pan);
    c.volume.next = Factor(input);
    SetNextBuses(c);
    Arrive(c);
    Send(c);
}
void MIXReleaseChannel(_AXVPB* voice) { Of(voice).voice = 0; }
void MIXSetInput(_AXVPB* voice, int level) { Of(voice).input = level; Of(voice).newInput = true; }
void MIXSetAuxA(_AXVPB* voice, int level) { Of(voice).reverb = level; Of(voice).newBuses = true; }
void MIXSetPan(_AXVPB* voice, int pan) { Of(voice).pan = ClampPan(pan); Of(voice).newBuses = true; }

// The game calls it once in each tick.
void MIXUpdateSettings()
{
    for (Channel& c : sChannels) {
        if (!c.voice || !(IsMoving(c) || c.newInput || c.newBuses)) continue;
        Arrive(c);
        if (c.newInput) c.volume.next = Factor(c.input);
        if (c.newBuses) SetNextBuses(c);
        c.newInput = c.newBuses = false;
        Send(c);
    }
}
}
