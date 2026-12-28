#pragma once
// Input for the controllers without a player. The same kind and seed give the same input on every system.
#include "game/engine.h"
#include "port/mouse_look.h"

// idle    controller connected, nothing pressed
// random  a new stick direction every quarter of a second, now and then one of the four face buttons
// walk    one direction for seconds, a new one when Tak gets no further; jumps and attacks: covers ground
// tour    all buttons, and every 45 retraces the avatar gets another guise, weapon, spirit animal or mode, is thrown, hit or killed; later also in cutscenes
// scenes  nothing pressed; the cutscenes of the level are started one after the other, at the latest after 900 retraces: first the one of a new power, then those of the level from the one that the seed chooses
// deaths  walk, and every 240 retraces a hit that kills: the avatar and the actors of the checkpoint come back in the middle of an update
// exits   the level ends as its scripts end it, without the way that leads there: Tak is put into the portal, or the level's script goes on where the last fight is won (exits.inc).
//         Then the same in the next level, and so on
// triggers  the same, but first Tak is put into every trigger box of the level, one after the other
// look    tour, with a mouse that looks around, in jerks and slowly, and rests at times
// mash    every button with START, both sticks and the triggers in bursts, two controllers that are pulled out at times
enum InputKind { INPUT_NONE, INPUT_IDLE, INPUT_RANDOM, INPUT_WALK, INPUT_MASH, INPUT_TOUR, INPUT_SCENES, INPUT_DEATHS, INPUT_EXITS, INPUT_TRIGGERS, INPUT_LOOK };

InputKind Input__Kind(const char* name);        // INPUT_NONE if there is no such kind
void Input__Begin(InputKind kind, U32 seed);
void Input__Look(PadLook* looks);               // the mice for the same reading, for gLookSource
void Input__Read(PadState* pads);               // the controllers for the next reading, one in each retrace; for gPadSource (sdk/pad.h)
