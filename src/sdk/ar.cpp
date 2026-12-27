// The libraries of the auxiliary memory: AR copies, ARQ keeps a queue on top of it.
#include "game/functions.h"
#include "game/sound.h"
#include "ar.h"
#include "dvd_callbacks.h"
#include <deque>
#include <stdio.h>
#include <stdlib.h>

unsigned char gAram[kAramSize];

namespace {
struct Transfer {
    AramRequest* request;
    void* owner;
    int type;
    char* ram;
    int aram;
    int length;
    void (*callback)(AramRequest*);
};
std::deque<Transfer> sQueue;        // the first one is under way when sBusy
bool sBusy;
bool sQueueStarted;                 // ARQInit was called: the end of every copy is told to the queue

void StartFirst()
{
    if (sBusy || sQueue.empty()) return;
    sBusy = true;
    const Transfer& t = sQueue.front();
    ARStartDMA(t.type, t.ram, t.aram, t.length);
}

// The interrupt at the end of a copy. It does not know whose copy it was: the end of one that the game started itself also ends the queue's.
void CopyDone()
{
    if (sBusy) {
        Transfer t = sQueue.front();
        if (t.callback) t.callback(t.request);
        sQueue.pop_front();
        sBusy = false;
    }
    StartFirst();
}

bool IsQueued(const void* owner)
{
    for (const Transfer& t : sQueue) if (t.owner == owner) return true;
    return false;
}
}

void Aram__Finish(const void* owner)
{
    while (owner && IsQueued(owner) && Callbacks__RunNextOf(CallbackSource::kAram)) {}
}

extern "C" {
void ARInit(int*, int) {}
char* ARGetBaseAddress() { return (char*)0x4000; }      // the first 16 KB belong to the operating system
int ARGetSize() { return kAramSize; }

int ARGetDMAStatus()
{
    WaitingCall call;
    return 0;
}

// type 0: into the auxiliary memory, 1: out of it.
void ARStartDMA(int type, void* ram, int aram, int length)
{
    if (aram < 0 || length < 0 || length > kAramSize - aram) {
        fprintf(stderr, "ARStartDMA: %d bytes at 0x%X do not fit into the 16 MB of auxiliary memory. The game stops, nothing was copied.\n", length, aram);
        abort();
    }
    DiscLog__Write(type == 0 ? "to_aram" : "from_aram", "", aram, length, 0);
    if (type == 0) memcpy(gAram + aram, ram, length);
    else memcpy(ram, gAram + aram, length);
    if (sQueueStarted) Callbacks__Add(CallbackSource::kAram, 0, 0, 1, [](int) { CopyDone(); });
}

void ARQInit() { sQueueStarted = true; }

// The console cuts requests of low priority into pieces. The game only makes them with high priority (1), in one piece.
void ARQPostRequest(AramRequest* request, void* owner, int type, int, void* source, int dest, int length, void (*callback)(AramRequest*))
{
    request->owner = owner;
    Transfer t = { request, owner, type, (char*)source, dest, length, callback };
    sQueue.push_back(t);
    StartFirst();
}
}
