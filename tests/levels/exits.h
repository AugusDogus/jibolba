#pragma once
// Leaves a level by its own scripts, without the way that leads there, and goes on in the next one. For the inputs "exits" and "triggers" (input.h).
#include "sdk/pad.h"
void Exits__Step(int reading, PadState& pad, bool allTriggers);
// The first level has been left, and the next one has run for 15 seconds
bool Exits__Done(int reading);
// "" or the level that the program began with, if its scripts did not lead out of it
const char* Exits__NotLeft();
