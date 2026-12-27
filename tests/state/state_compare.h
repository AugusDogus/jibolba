// Compares the memory of the running game with a memory image of the reference, member by member (tests/state/README.md).
#pragma once
#include "state_table.h"

// Before the game loads anything: remembers how the chunks of the disc were converted.
void StateCompare__Watch();
// Writes every difference to `out` and the ones that `known` does not name to the screen. Returns their number, or -1 if a file cannot be read.
// `tape` and `moment` choose the lines of `known`.
// `unset` is a file with the places that nobody has written. A first run of the game with the value 205 in new memory writes it, where that value is
// still there; a second one with 0 does not compare these places. With `write` the first of the two is meant: then nothing but the file matters.
int StateCompare__Run(const StateTable& table, const char* image, const char* known, const char* tape, const char* moment, const char* out, const char* unset, bool write);
