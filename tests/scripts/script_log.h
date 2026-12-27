// Writes script.tsv, state.tsv and events.tsv of a run of the native port, with the columns of the reference (reference/README.md).
// Only in programs that are linked with the logged units of the game (scripts.cmake).
#pragma once
#include "script_hooks.h"
#include <string>

void ScriptLog__Start(const std::string& directory);
void ScriptLog__Stop();
void ScriptLog__Retrace();              // the line of state.tsv: at each retrace, before anything else happens in it
extern void (*gScriptLogEvent)(const std::string& what, const std::string& argument);      // called for each event, after it was written
extern bool gScriptLogQuiet;           // no events: for calls that the test makes itself, which the reference does not write down either
