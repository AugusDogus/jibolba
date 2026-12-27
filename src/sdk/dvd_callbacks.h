#pragma once
// When the callbacks of the disc drive and of the auxiliary memory come. On the console they are interrupts. Here the data is there at once, and the
// callback comes a counted number of questions of the game later, or at the next retrace, always on the thread that has the turn. No time and no
// speed of a computer has a part in it, so a run can be repeated. The rule is number 4 of reference/README.md.
#include <functional>
#include <stdio.h>

// Stands at the top of every SDK function that a program calls while it waits: OSGetTime, OSGetTick, OSDisableInterrupts, OSReceiveMessage,
// OSSleepThread, VIWaitForRetrace, DVDGetCommandBlockStatus, DVDGetDriveStatus, ARGetDMAStatus. Counts the call, and gives out what is due when the
// function returns.
struct WaitingCall {
    WaitingCall();
    ~WaitingCall();
};

// Around every other call of a function that the console calls from an interrupt (retrace, sound): no callback of the disc comes within it.
struct InterruptScope {
    InterruptScope();
    ~InterruptScope();
    static bool IsActive();     // whether one is running: no thread may wait or change then
};

enum class CallbackSource { kDisc, kAram };

// `run` gets `result` after `waits` more waiting calls. `about` is what the callback belongs to: the file, or 0.
void Callbacks__Add(CallbackSource source, const void* about, int result, int waits, std::function<void(int result)> run);
void Callbacks__RunAll();                                   // at a retrace: all that are waiting, and those that they add
void Callbacks__Cancel(const void* about, int result);      // calls those of this file now, with this result
bool Callbacks__RunNextOf(CallbackSource source);           // calls the first one of this kind now; false if there is none
long long Callbacks__Waits();                               // waiting calls since the start

// Writes a line for each operation of disc and auxiliary memory behind this head, as files.tsv of the reference has them. 0: none.
#define DISC_LOG_HEAD "retrace\twaits\twhat\tname\toffset\tlength\tresult"
void DiscLog__Open(FILE* file);
void DiscLog__Write(const char* what, const char* name, int offset, unsigned length, int result);
