#pragma once
// The stubs of the console's libraries (null_*.cpp) stand in for functions that the port does not have yet. Each one has the prototype that the game
// uses, counts its calls and gives the result of a console on which nothing happens: no voice is free, no card is inserted, no movie opens.
// They are weak and are linked last, so a real function of the same name takes the place of its stub, whether it is in the port or in a library.
// Apple's linker does not keep to that by itself, see extern/pictures.cmake; tools/mac looks whether a stub has won.
// Then the stub can be deleted; tools/stubs lists which ones a program still uses.
void NullFunctions__Report();       // prints which stubs were called, and how often
extern bool gPrintNullCalls;        // print the first call of each stub with its arguments, on stderr. Also switched on by the environment: JIBOLBA_PRINT_STUBS=1
