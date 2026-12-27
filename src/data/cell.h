#pragma once
#include "port/types.h"         // has port/script_cell.h
extern int gOutsideCount;       // addresses outside of the arena that have a script cell
// Such an address by its number, 0 to gOutsideCount - 1.
const void* ScriptCell__OutsideAddress(int number);
// Whether an address belongs to the program or to a library that it has loaded: a constant, a static or a function, not a host stack and not
// memory of malloc. Where the system cannot tell, the answer is always yes.
bool Program__Owns(const void* address);
