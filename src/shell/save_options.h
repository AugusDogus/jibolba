#pragma once
// What the page Game of the Options menu does with the player's saved games: it adds one from a .gci file, and shows where they are. `cardFile` is the file of the
// memory card, "" if the slot is empty. Call it once, behind file_dialog::Start.
#include <string>
void SaveOptions__Start(const std::string& cardFile);
