// Forced into every file of the port (-include): game/string.h declares the table _ctype_ of the console's C library, and <ctype.h> of Android has a
// variable of that name with another type. So <ctype.h> comes first, and the table gets the name that CMakeLists.txt gives it in the game's units.
#pragma once
#include <ctype.h>
#define _ctype_ Game__CharacterClasses
