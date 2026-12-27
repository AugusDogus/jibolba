// AX (voices), AXFX (reverb) and MIX (volumes): silence. No voice is ever free, so the functions for a voice are not reached.
#include "null_call.h"
#include "game/sound.h"

NULL_FUNCTIONS_BEGIN
void AXInit() { NULL_CALL(); }
void AXSetCompressor(int on) { NULL_CALL(on); }
void AXRegisterCallback(void (*callback)()) { NULL_CALL(callback); }
void AXRegisterAuxACallback(void (*callback)(void* buffers, ReverbEffect* reverb), ReverbEffect* reverb) { NULL_CALL(callback, reverb); }
_AXVPB* AXAcquireVoice(int priority, void (*onLost)(_AXVPB* voice), void* userContext) { NULL_CALL(priority, onLost, userContext); return 0; }
void AXFreeVoice(_AXVPB* voice) { NULL_CALL(voice); }
void AXSetVoicePriority(_AXVPB* voice, int priority) { NULL_CALL(voice, priority); }
int AXSetVoiceSrcType(_AXVPB* voice, int type) { NULL_CALL(voice, type); return 0; }
void AXSetVoiceState(_AXVPB* voice, int state) { NULL_CALL(voice, state); }
void AXSetVoiceType(_AXVPB* voice, int type) { NULL_CALL(voice, type); }
void AXSetVoiceAddr(_AXVPB* voice, AxVoiceAddr* addr) { NULL_CALL(voice, addr); }
void AXSetVoiceAdpcm(_AXVPB* voice, AxVoiceAdpcm* adpcm) { NULL_CALL(voice, adpcm); }
void AXSetVoiceSrc(_AXVPB* voice, AxVoiceSrc* src) { NULL_CALL(voice, src); }
int AXSetVoiceSrcRatio(_AXVPB* voice, float ratio) { NULL_CALL(voice, ratio); return 0; }
void AXSetVoiceAdpcmLoop(_AXVPB* voice, AxVoiceAdpcmLoop* loop) { NULL_CALL(voice, loop); }

void AXFXReverbStdInit(ReverbEffect* reverb) { NULL_CALL(reverb); }
void AXFXReverbStdShutdown(ReverbEffect* reverb) { NULL_CALL(reverb); }
void AXFXReverbStdCallback(void* buffers, ReverbEffect* reverb) { NULL_CALL(buffers, reverb); }
void AXFXSetHooks(void* (*alloc)(int size), int (*free)(void* block)) { NULL_CALL(alloc, free); }

void MIXInit() { NULL_CALL(); }
void MIXSetSoundMode(int mode) { NULL_CALL(mode); }
void MIXInitChannel(_AXVPB* voice, int mode, int input, int auxA, int auxB, int pan, int span, int fader) { NULL_CALL(voice, mode, input, auxA, auxB, pan, span, fader); }
void MIXReleaseChannel(_AXVPB* voice) { NULL_CALL(voice); }
void MIXSetInput(_AXVPB* voice, int level) { NULL_CALL(voice, level); }
void MIXSetAuxA(_AXVPB* voice, int level) { NULL_CALL(voice, level); }
void MIXSetPan(_AXVPB* voice, int pan) { NULL_CALL(voice, pan); }
void MIXUpdateSettings() { NULL_CALL(); }
NULL_FUNCTIONS_END
