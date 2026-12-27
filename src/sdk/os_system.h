#pragma once
// What the player or the host tells the operating system library.
extern bool gResetButton;           // the reset button of the console is held down; the game resets when it is let go
extern bool gStereo;                // the sound mode of the console's own menu; the game changes it with its settings
extern void (*gOnStereo)(bool stereo);     // called when the game has changed it, to keep it for the next start
