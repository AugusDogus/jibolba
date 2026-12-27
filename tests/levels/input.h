#pragma once
// Input for the controllers without a player. The same kind and seed give the same input on every system.
#include "game/engine.h"

// idle    controller connected, nothing pressed
// random  a new stick direction every quarter of a second, now and then one of the four face buttons
// walk    one direction for seconds, a new one when Tak gets no further; jumps and attacks: covers ground
// mash    every button with START, both sticks and the triggers in bursts, two controllers that are pulled out at times
enum InputKind { INPUT_NONE, INPUT_IDLE, INPUT_RANDOM, INPUT_WALK, INPUT_MASH };

InputKind Input__Kind(const char* name);        // INPUT_NONE if there is no such kind
void Input__Begin(InputKind kind, U32 seed);
void Input__Read(PadState* pads);               // the controllers for the next reading, one in each retrace; for gPadSource (sdk/pad.h)
