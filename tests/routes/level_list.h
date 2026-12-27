#pragma once
// What a level consists of, as text, for people who look for the way through it. The files have texts of the disc and belong into no repository.
#include "port/types.h"
#include <map>
#include <string>
extern std::map<U32, std::string> gNames;       // by the hash; from read_scripts.py --names
// DIR/actors.txt: each actor with its class, place and scripts; DIR/points.txt: the named points; DIR/scripts/NAME.txt: the code of each script
// that is loaded, which read_scripts.py turns into something readable. The folders have to be there.
void LevelList__Write(const std::string& dir);
// Prints what WHAT asks for: "look", "near RADIUS", "actor NAME", "vars NAME" (of the scripts of the actors with exactly this name), "data". False if it is none of these.
bool LevelList__Show(const std::string& what, const std::string& more);
