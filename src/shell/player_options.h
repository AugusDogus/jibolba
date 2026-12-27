#pragma once
// Connects the settings of the Options menu (options/options.h) with the settings file and with the parts of the player's program that do not provide theirs themselves.
// Call it once, behind app::Start, window::Open and input::Connect. `quit` is what "Quit Game" does.
void PlayerOptions__Start(void (*quit)());
