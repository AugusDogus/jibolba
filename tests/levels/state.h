#pragma once
// What two runs of the same level with the same input must have in common on every system.
void State__Print(int picture);         // one line: level, number of actors, hash of their places and speeds, seeds of the random numbers
void State__PrintActors(int picture);   // every actor with all digits, to find the first one that differs
void State__Summary();                  // how far Tak went, levels seen, actors without a place
