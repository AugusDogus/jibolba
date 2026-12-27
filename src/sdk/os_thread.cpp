// Threads, mutexes and message queues of the operating system library. The objects of the game (OSThread, OSMutex, OSMessageQueue) keep the console's
// size and are only names here: what belongs to them is in tables under their address.
#include "os_thread.h"
#include "dvd_callbacks.h"
#include "game/functions.h"
#include "os_context.h"
#include "os_time.h"
#include "vi.h"
#include <deque>
#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unordered_map>
#include <vector>

namespace {
enum class State { kReady, kRunning, kWaiting, kEnded };
enum class Wait { kNothing, kRetrace, kMessage, kRoomInQueue, kMutex, kEndOfThread };
const char* const kWaitNames[] = { "nothing", "a retrace", "a message", "room in a queue", "a mutex", "the end of a thread" };

struct Thread {
    const void* object;             // the OSThread
    void* (*entry)(void*);
    void* argument;
    int priority;                   // a small number goes first
    bool detached;                  // nobody asks for its result
    int suspended;                  // depth; it runs only at 0
    State state;
    Wait waitsFor;
    const void* waitsOn;            // the queue, mutex or thread
    void* result;
    bool interrupts;                // whether they are on, kept while other threads run
    StackContext* stack;
    StackContext* running;          // `stack`, or that of the task that it is in
};
struct Mutex { Thread* owner; int count; };
struct Queue { std::deque<void*> messages; size_t size; };

enum { kFirstPriority = 16 };
char sFirstObject[0x318];                                   // OSThread of the first thread
std::vector<std::unique_ptr<Thread>> sThreads;              // in the order of their creation
Thread* sCurrent;
std::unique_ptr<Thread> sEnded;                             // ended by itself; its stack is given back from the next one
int sNoSwitch;                                              // depth of OSDisableScheduler
bool sInRetrace;
bool sInterrupts = true;                                    // of the present thread
std::vector<void (*)()> sOnPoll;
StackContext* sHost;                                        // of the caller of Threads__Run
GameEnd sEnd;
void (*sHostCall)();                                        // for sHost to call, and
StackContext* sHostCaller;                                  // where to go on afterwards

// The game's constructors already make mutexes, before those of this file have run.
std::unordered_map<const void*, Mutex>& Mutexes() { static std::unordered_map<const void*, Mutex> mutexes; return mutexes; }
std::unordered_map<const void*, Queue>& Queues() { static std::unordered_map<const void*, Queue> queues; return queues; }

[[noreturn]] void Stop(const char* why, const void* object)
{
    fprintf(stderr, "Threads: %s (%p, retrace %lld).\n", why, object, gRetraces);
    Threads__Print();
    abort();
}

Thread* Find(const void* object)
{
    for (auto& t : sThreads) if (t->object == object) return t.get();
    return 0;
}

// The one whose turn it is: the first of those with the highest priority.
Thread* Pick()
{
    Thread* best = 0;
    for (auto& t : sThreads) {
        bool ready = (t->state == State::kReady || t->state == State::kRunning) && !t->suspended;
        if (ready && (!best || t->priority < best->priority)) best = t.get();
    }
    return best;
}

void Bury()
{
    if (!sEnded) return;
    StackContext__Release(sEnded->stack);
    sEnded.reset();
}

void SwitchTo(Thread* next)
{
    Thread* self = sCurrent;
    if (self && self->state == State::kRunning) self->state = State::kReady;
    next->state = State::kRunning;
    if (next == self) return;
    self->interrupts = sInterrupts;
    sCurrent = next;
    StackContext__Switch(self->running, next->running);
    sInterrupts = sCurrent->interrupts;
    Bury();
}

// Within a function that the console calls from an interrupt. It runs to its end before anything else does.
bool InInterrupt() { return sInRetrace || InterruptScope::IsActive(); }

// After something has made threads ready: goes to one of higher priority.
void Reschedule()
{
    if (sNoSwitch || InInterrupt()) return;
    Thread* best = Pick();
    if (best && best->priority < sCurrent->priority) SwitchTo(best);
}

void RunRetrace()
{
    sInRetrace = true;
    Retrace__Run();
    sInRetrace = false;
}

// The present thread cannot go on: runs the others until it can.
void Block()
{
    if (InInterrupt()) Stop("a callback of the retrace, the disc or the sound has to wait, which can never end", sCurrent->waitsOn);
    for (;;) {
        if (Thread* next = Pick()) return SwitchTo(next);
        bool any = false;
        for (auto& t : sThreads) any |= t->state == State::kWaiting && t->waitsFor == Wait::kRetrace && !t->suspended;
        if (!any) Stop("all threads wait for each other", 0);
        Time__WaitForRetrace();
        RunRetrace();
    }
}

void WaitFor(Wait what, const void* object)
{
    sCurrent->state = State::kWaiting;
    sCurrent->waitsFor = what;
    sCurrent->waitsOn = object;
    Block();
}

void Wake(Wait what, const void* object)
{
    for (auto& t : sThreads) if (t->state == State::kWaiting && t->waitsFor == what && t->waitsOn == object) t->state = State::kReady;
}

// The first thread; also sets up the rest at the first call.
Thread* Start()
{
    auto first = std::make_unique<Thread>();
    first->object = sFirstObject;
    first->priority = kFirstPriority;
    first->state = State::kRunning;
    first->interrupts = true;
    first->stack = first->running = StackContext__OfHost();
    sCurrent = first.get();
    sThreads.push_back(std::move(first));
    Retrace__On(kRetraceWake, [] { Wake(Wait::kRetrace, 0); });
    gWaitForRetrace = [] { WaitFor(Wait::kRetrace, 0); };
    return sCurrent;
}
Thread* Current() { return sCurrent ? sCurrent : Start(); }

void End(Thread* t, void* result)
{
    t->state = State::kEnded;
    t->result = result;
    for (auto& [object, mutex] : Mutexes()) {
        if (mutex.owner != t) continue;
        mutex = { 0, 0 };
        Wake(Wait::kMutex, object);
    }
    Wake(Wait::kEndOfThread, t->object);
    bool self = t == sCurrent;
    if (!self) { StackContext__Release(t->stack); t->stack = 0; }
    if (!t->detached && !self) return;
    for (auto at = sThreads.begin(); at != sThreads.end(); ++at) {
        if (at->get() != t) continue;
        if (self) {
            sEnded = std::move(*at);
            // The next stack frees this record, so OSJoinThread gets one without a stack.
            if (!t->detached) *at = std::make_unique<Thread>(Thread{ t->object, 0, 0, t->priority, false, 0, State::kEnded, Wait::kNothing, 0, result, true, 0, 0 });
            else sThreads.erase(at);
        } else sThreads.erase(at);
        break;
    }
    if (self) Block();
}

void ThreadMain(void* p)
{
    Bury();
    sInterrupts = true;
    Thread* t = (Thread*)p;
    End(t, t->entry(t->argument));
}

Queue& QueueOf(const void* object)
{
    auto it = Queues().find(object);
    if (it == Queues().end()) Stop("a message queue is used before OSInitMessageQueue", object);
    return it->second;
}
void (*sGame)();

double sWatchGaps;                  // milliseconds, 0: off
clock_t sLastPoll;                  // in time of this processor, so that other programs do not count
void WatchGap()
{
    double gap = (clock() - sLastPoll) * 1000.0 / CLOCKS_PER_SEC;
    if (gap >= sWatchGaps) printf("poll: nothing for %.1f ms up to retrace %lld\n", gap, gRetraces);
    sLastPoll = clock();
}
}

GameEnd Threads__Run(void (*game)())
{
    if (sHost || sThreads.size() > 1) Stop("Threads__Run comes too late, there are threads already", 0);
    sGame = game;
    Thread* first = Current();          // often there already: the game's constructors lock mutexes. It moves to its new stack
    sHost = first->stack;
    first->stack = first->running = StackContext__Create([](void*) { sGame(); Threads__Leave(GameEnd::kFinished); }, 0, "the game's first thread");
    StackContext__Switch(sHost, first->running);
    while (sHostCall) {
        void (*function)() = sHostCall;
        StackContext* caller = sHostCaller;
        sHostCall = 0;
        function();
        StackContext__Switch(sHost, caller);
    }
    return sEnd;
}

void Threads__OnHostStack(void (*function)())
{
    if (!sHost) return function();
    if (sHostCall) Stop("Threads__OnHostStack is called by itself", 0);
    sHostCall = function;
    sHostCaller = sCurrent->running;
    StackContext__Switch(sHostCaller, sHost);
}

void Threads__Leave(GameEnd end)
{
    if (!sHost) { fflush(stdout); _Exit(0); }
    sEnd = end;
    StackContext__Switch(sCurrent->running, sHost);
    abort();
}

StackContext* Threads__CurrentStack() { return Current()->running; }
void Threads__SwitchStack(StackContext* to)
{
    StackContext* from = Current()->running;
    sCurrent->running = to;
    StackContext__Switch(from, to);
}

void Threads__Poll()
{
    if (!sCurrent || !sInterrupts || sNoSwitch || InInterrupt()) return;
    if (sWatchGaps) WatchGap();
    for (void (*function)() : sOnPoll) {
        InterruptScope scope;
        function();
    }
    if (!Time__IsRetraceDue()) return;
    RunRetrace();
    Reschedule();
}
void Threads__OnPoll(void (*function)()) { sOnPoll.push_back(function); }

void Threads__WatchGaps(double leastMilliseconds)
{
    sWatchGaps = leastMilliseconds;
    sLastPoll = clock();
}

void Threads__Print()
{
    for (auto& t : sThreads) {
        fprintf(stderr, "  thread %p, priority %d%s: ", t->object, t->priority, t->suspended ? ", suspended" : "");
        if (t->state == State::kWaiting) fprintf(stderr, "waits for %s %p\n", kWaitNames[(int)t->waitsFor], t->waitsOn);
        else fprintf(stderr, "%s\n", t->state == State::kEnded ? "ended" : t->state == State::kReady ? "ready" : "runs");
    }
}

extern "C" {
char* OSGetCurrentThread() { return (char*)Current()->object; }

int OSCreateThread(void* object, void* (*entry)(void*), void* argument, void*, unsigned, int priority, unsigned short detached)
{
    Current();
    for (auto at = sThreads.begin(); at != sThreads.end(); ++at) {
        if ((*at)->object != object) continue;
        if ((*at)->state != State::kEnded) Stop("OSCreateThread for a thread that has not ended", object);
        sThreads.erase(at);
        break;
    }
    auto t = std::make_unique<Thread>();
    t->object = object;
    t->entry = entry;
    t->argument = argument;
    t->priority = priority;
    t->detached = detached & 1;
    t->suspended = 1;
    t->interrupts = true;
    t->state = State::kReady;
    t->stack = t->running = StackContext__Create(ThreadMain, t.get(), "a thread");
    sThreads.push_back(std::move(t));
    return 1;
}

// Both return the depth from before.
int OSResumeThread(void* object)
{
    Current();
    Thread* t = Find(object);
    if (!t || !t->suspended) return 0;
    int before = t->suspended--;
    Reschedule();
    return before;
}
int OSSuspendThread(void* object)
{
    Current();
    Thread* t = Find(object);
    if (!t) return 0;
    int before = t->suspended++;
    if (t == sCurrent) {
        t->state = State::kReady;
        Block();
    }
    return before;
}

void OSCancelThread(void* object)
{
    Current();
    Thread* t = Find(object);
    if (!t || t->state == State::kEnded) return;
    End(t, (void*)-1);
    Reschedule();
}

int OSIsThreadTerminated(void* object)
{
    Thread* t = Find(object);
    return !t || t->state == State::kEnded;
}

int OSJoinThread(void* object, void* result)
{
    Current();
    Thread* t = Find(object);
    if (!t || t->detached) return 0;
    if (t->state != State::kEnded) WaitFor(Wait::kEndOfThread, object);
    for (auto at = sThreads.begin(); at != sThreads.end(); ++at) {
        if ((*at)->object != object) continue;
        if (result) *(void**)result = (*at)->result;
        sThreads.erase(at);
        return 1;
    }
    return 0;
}

void OSDisableScheduler() { sNoSwitch++; }
void OSEnableScheduler()
{
    if (!sNoSwitch) Stop("OSEnableScheduler without OSDisableScheduler", 0);
    if (--sNoSwitch == 0 && sCurrent) Reschedule();
}

// Each returns whether they were on.
int OSDisableInterrupts()
{
    WaitingCall call;
    bool before = sInterrupts;
    sInterrupts = false;
    return before;
}
int OSEnableInterrupts()
{
    bool before = sInterrupts;
    sInterrupts = true;
    Threads__Poll();
    return before;
}
void OSRestoreInterrupts(int enabled)
{
    sInterrupts = enabled != 0;
    Threads__Poll();
}

void OSInitMutex(void* object) { Mutexes()[object] = { 0, 0 }; }
void OSLockMutex(void* object)
{
    Thread* self = Current();
    Threads__Poll();
    Mutex& mutex = Mutexes()[object];
    while (mutex.owner && mutex.owner != self) WaitFor(Wait::kMutex, object);
    mutex.owner = self;
    mutex.count++;
}
void OSUnlockMutex(void* object)
{
    Mutex& mutex = Mutexes()[object];
    if (!mutex.owner || mutex.owner != sCurrent || --mutex.count) return;
    mutex.owner = 0;
    Wake(Wait::kMutex, object);
    Reschedule();
}

void OSInitMessageQueue(void* object, void*, int size)
{
    Queue& queue = Queues()[object];
    queue.messages.clear();
    queue.size = size;
}
int OSSendMessage(void* object, void* message, int wait)
{
    Current();
    Queue& queue = QueueOf(object);
    while (queue.messages.size() >= queue.size) {
        if (!wait) return 0;
        WaitFor(Wait::kRoomInQueue, object);
    }
    queue.messages.push_back(message);
    Wake(Wait::kMessage, object);
    Reschedule();
    return 1;
}
int OSReceiveMessage(void* object, void* message, int wait)
{
    Current();
    WaitingCall call;
    Threads__Poll();
    Queue& queue = QueueOf(object);
    while (queue.messages.empty()) {
        if (!wait) return 0;
        WaitFor(Wait::kMessage, object);
    }
    if (message) *(void**)message = queue.messages.front();
    queue.messages.pop_front();
    Wake(Wait::kRoomInQueue, object);
    Reschedule();
    return 1;
}
}
