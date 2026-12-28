#pragma once
// The controllers behind PADRead. Without a source there is one in the first port, and nobody touches it.
#include "input_tape.h"

// Fills in all four ports; the window, a test or a random generator. Called when the game reads the controllers, once in a retrace.
extern void (*gPadSource)(PadState* pads);
// How far the mouse of each port has turned the view since the last call; asked behind gPadSource. May be 0.
extern void (*gLookSource)(PadLook* looks);
// What the pointer has done in the menus since the last call. May be 0.
extern void (*gPointSource)(PadPoint* point);
// The rumble motors that shall run from now on, bit 0 for the first port. Called whenever the game sends commands. May be 0.
extern void (*gPadMotors)(unsigned ports);

void Pad__Play(const InputTape* tape);      // from now on the tape is all the game gets, whatever the source says, and the order of the pause menu is the tape's; 0 ends it
void Pad__Record(InputTape* tape);          // everything the game gets goes onto this tape as well; 0 ends it
