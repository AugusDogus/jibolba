#pragma once
// The sound of a game that stands still. Now and then the computer stops the game for some tenths of a second: the graphics driver lets another program go first, a pipeline
// has to be compiled, a drive is slow. The sound device does not wait. So a copy of all that is heard is kept with each retrace, and when the game brings nothing more, the
// thread of the device goes on with that copy: music, voices and the reverb sound as they would if nothing new happened in the game. Nothing of the game sees or changes this.
// The ticks that the game makes afterwards for the same time are left out (src/shell/sound_queue.h).
namespace sound_ahead {
void Start();                                   // for a player: from now on copies are kept
// The next tick, 160 pairs. `anew`: the one behind the last tick of the game; otherwise the one behind the last tick from here. false: there is none. On any thread.
bool Next(bool anew, short (*pairs)[2]);
}
