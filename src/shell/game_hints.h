#pragma once
// Tells the hints of the game (options/hints.h) what the player holds, as input.h knows it.
#include "input.h"
#include "options/hints.h"
void GameHints__Start();
std::string GameHints__Name(int player, hints::Control control, bool inPlay);      // hints::Source::name
