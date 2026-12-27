#pragma once
extern int gCountedRetrace;                     // from this retrace to the next one; -1 for none
bool CallCounts__Write(const char* path);       // one line for each function: address from gArena on, calls. False if the file cannot be written
