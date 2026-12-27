#pragma once
// The auxiliary memory: 16 MB of their own, where the game keeps its sounds. Addresses are offsets into it, and their numbers are the console's.
enum { kAramSize = 0x1000000 };
extern unsigned char gAram[kAramSize];
void Aram__Finish(const void* owner);       // the queued transfers of this owner are done, with their callbacks, when it returns
