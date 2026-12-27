// The rules of the threads, tasks and the clock (src/sdk/os_*.cpp), without the game's data: thread_test. Exit code 0 if all hold.
#include "game/functions.h"
#include "game/list.h"
#include "game/tasks.h"
#include "port/arena.h"
#include "port/sdk.h"
#include "sdk/os_system.h"
#include "sdk/os_thread.h"
#include "sdk/os_time.h"
#include "sdk/vi.h"
#include <chrono>
#include <stdio.h>
#include <string>
#include <unistd.h>

namespace {
int sFailed;
std::string sLog;                   // what ran, a letter for each step
void Check(const char* what, bool good) { if (!good) { printf("FAILED: %s\n", what); sFailed++; } }
void CheckLog(const char* what, const char* wanted)
{
    if (sLog != wanted) { printf("FAILED: %s: %s, should be %s\n", what, sLog.c_str(), wanted); sFailed++; }
    sLog.clear();
}

typedef char ThreadMemory[0x318];
typedef char SmallObject[0x20];
void Create(ThreadMemory& thread, void* (*entry)(void*), void* argument, int priority, int detached = 1)
{
    OSCreateThread(thread, (void*)entry, argument, 0, 0, priority, detached);
}
bool InArena(const void* p) { return p >= gArena && p < gArena + kArenaSize; }

void Priorities()
{
    static ThreadMemory high, low, equal;
    auto run = [](void* name) -> void* {
        sLog += (const char*)name;
        VIWaitForRetrace();
        sLog += (const char*)name;
        return 0;
    };
    Create(low, run, (void*)"l", 20);
    Create(equal, run, (void*)"e", 16);
    Create(high, run, (void*)"h", 3);
    sLog += "m";
    OSResumeThread(low);
    OSResumeThread(equal);
    sLog += "m";
    OSResumeThread(high);           // runs at once, up to its wait
    sLog += "m";
    long long before = gRetraces;
    VIWaitForRetrace();             // the others first, then the retrace, then all by priority
    sLog += "m";
    Check("one retrace for four waits", gRetraces == before + 1);
    VIWaitForRetrace();
    CheckLog("order of priorities", "mmhmelhmel");
    Check("ended threads", OSIsThreadTerminated(high) && OSIsThreadTerminated(low) && OSIsThreadTerminated(equal));
}

void Messages()
{
    static ThreadMemory reader, writer;
    static SmallObject queue;
    static S32 buffer[2];           // too small for two pointers, as in the game
    OSInitMessageQueue(queue, buffer, 2);
    void* message = 0;
    Check("empty queue", !OSReceiveMessage(queue, &message, 0));
    Check("two messages", OSSendMessage(queue, (void*)&message, 0) && OSSendMessage(queue, (void*)2, 0));
    Check("full queue", !OSSendMessage(queue, (void*)3, 0));
    Check("first message whole", OSReceiveMessage(queue, &message, 0) && message == &message);
    Check("second message", OSReceiveMessage(queue, &message, 1) && message == (void*)2);

    Create(reader, [](void*) -> void* {
        for (int i = 0; i < 3; i++) {
            void* got;
            OSReceiveMessage(queue, &got, 1);
            sLog += (char)(PointerBits)got;
        }
        return 0;
    }, 0, 14);
    OSResumeThread(reader);
    OSSendMessage(queue, (void*)'a', 0);
    sLog += "1";
    OSDisableScheduler();
    OSSendMessage(queue, (void*)'b', 0);
    sLog += "2";
    OSEnableScheduler();            // only now
    sLog += "3";
    OSSendMessage(queue, (void*)'c', 0);
    CheckLog("a message to a thread of higher priority", "a12b3c");

    Create(writer, [](void*) -> void* {
        for (char c = 'x'; c <= 'z'; c++) { OSSendMessage(queue, (void*)(PointerBits)c, 1); sLog += c; }
        return 0;
    }, 0, 14);
    OSResumeThread(writer);         // waits for room at the third
    sLog += "-";
    OSReceiveMessage(queue, 0, 0);
    CheckLog("a thread that waits for room", "xy-z");
}

void MutexesAndCancel()
{
    static ThreadMemory a, b;
    static SmallObject mutex;
    OSInitMutex(mutex);
    OSLockMutex(mutex);
    OSLockMutex(mutex);
    auto lock = [](void* name) -> void* {
        OSLockMutex(mutex);
        sLog += (const char*)name;
        VIWaitForRetrace();
        OSUnlockMutex(mutex);
        return 0;
    };
    Create(a, lock, (void*)"a", 10);
    Create(b, lock, (void*)"b", 11);
    OSResumeThread(a);
    OSResumeThread(b);
    OSUnlockMutex(mutex);
    sLog += "1";
    OSUnlockMutex(mutex);
    sLog += "2";
    OSCancelThread(a);              // it has the mutex and waits for a retrace
    sLog += "3";
    VIWaitForRetrace();
    CheckLog("mutex", "1a2b3");
    Check("cancelled thread", OSIsThreadTerminated(a) && OSIsThreadTerminated(b));
}

void SuspendAndJoin()
{
    static ThreadMemory thread;
    Create(thread, [](void* p) -> void* {
        Check("local objects lie in the arena", InArena(&p));
        for (int i = 0; i < 3; i++) { sLog += "t"; VIWaitForRetrace(); }
        return (void*)&sLog;
    }, 0, 14, 0);
    OSResumeThread(thread);
    Check("depth before", OSSuspendThread(thread) == 0 && OSSuspendThread(thread) == 1);
    VIWaitForRetrace();
    VIWaitForRetrace();
    CheckLog("a suspended thread stands still", "t");
    OSResumeThread(thread);
    CheckLog("suspended twice", "");
    OSResumeThread(thread);         // its retrace has come meanwhile
    CheckLog("goes on", "t");
    void* result = 0;
    Check("not ended", !OSIsThreadTerminated(thread));
    Check("join", OSJoinThread(thread, &result) && result == &sLog);
    CheckLog("join waits", "t");
}

ThreadMemory sHelper;
void TaskEntry()
{
    Check("local objects of a task lie in the arena", InArena(__builtin_frame_address(0)));
    const char* name = (const char*)gCurrentTask->buf;
    float kept = name[0] * 0.5f;
    sLog += name;
    Task__SleepSteps(1);
    sLog += name;
    VIWaitForRetrace();             // the whole thread waits, with the task on it, and another thread runs
    sLog += name;
    Check("registers of a task", kept == name[0] * 0.5f);
    Task__Exit();
}
void Tasks()
{
    int ended = 0;
    static int* count;
    count = &ended;
    Task__InitializePool(4);
    auto create = [](const char* name, int priority) {
        Task* task = Task__Create(TaskEntry, [](Task*) { ++*count; }, priority, priority, 0x1000, 0x20, 0);
        strcpy((char*)task->buf, name);
        return task;
    };
    create("a", 1);
    create("b", 2);
    Task* killed = create("c", 3);
    Create(sHelper, [](void*) -> void* { for (int i = 0; i < 2; i++) { VIWaitForRetrace(); sLog += "h"; } return 0; }, 0, 14);
    OSResumeThread(sHelper);
    Task__UpdateAll(0, 0, 0);
    CheckLog("tasks by priority", "cba");
    Task__Kill(killed);
    Task__UpdateAll(0, 0, 0);
    CheckLog("a task that waits for a retrace", "bhbaha");
    Check("ended tasks", ended == 3 && !gActiveTasks.head && !gEndedTasks.head && !gCurrentTask);
    for (int i = 0; i < 1000; i++) {            // stacks are given back
        create("x", 1);
        if (i % 2) Task__KillAll();
        else for (int k = 0; k < 2; k++) Task__UpdateAll(0, 0, 0);
    }
    sLog.clear();
    create("y", 1);
    Task__UpdateAll(0, 0, 0);
    Task__ShutdownPool();
    sLog.clear();
}

void CountedClock()
{
    VIWaitForRetrace();
    long long at = gRetraces * kTicksPerRetrace;
    long long first = OSGetTime(), second = OSGetTime();
    Check("a retrace lifts the clock", first == at + 5000);
    Check("each question takes 5,000 ticks", second == at + 10000);
    static ThreadMemory thread;
    static bool stop;
    Create(thread, [](void*) -> void* { while (!stop) { VIWaitForRetrace(); sLog += "t"; } return 0; }, 0, 1);
    OSResumeThread(thread);
    Time__RetraceEvery(10);
    for (int i = 0; i < 35; i++) LoadIdleCallback();
    CheckLog("retraces in the middle of things", "ttt");
    int before = OSDisableInterrupts();
    Check("interrupts were on", before == 1 && OSDisableInterrupts() == 0);
    for (int i = 0; i < 100; i++) LoadIdleCallback();
    CheckLog("no retrace without interrupts", "");
    OSRestoreInterrupts(before);
    stop = true;
    Time__RetraceEvery(0);
    VIWaitForRetrace();
    sLog.clear();
}

void RealClock()
{
    static ThreadMemory thread;
    static bool stop;
    Create(thread, [](void*) -> void* { while (!stop) { VIWaitForRetrace(); sLog += "t"; } return 0; }, 0, 1);
    OSResumeThread(thread);
    auto now = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    long long asked = OSGetTime();
    Time__UseHostClock();
    double start = now();
    long long retraces = gRetraces;
    long long last = asked;
    bool forward = true;
    while (now() - start < 0.2) { long long t = OSGetTime(); forward &= t >= last; last = t; }      // never waits
    Check("the clock never goes back", forward);
    double passed = now() - start, ticks = (double)(last - asked) / kTicksPerSecond, wanted = passed * 59.94;
    Check("each retrace wakes the other thread", sLog.size() == (size_t)(gRetraces - retraces));
    if (passed < 0.24) {            // else a busy computer has let us wait too long to say
        Check("speed of the clock", ticks > passed - 0.05 && ticks < passed + 0.05);
        Check("retraces while a thread is busy", gRetraces - retraces > wanted - 3 && gRetraces - retraces < wanted + 3);
    }
    retraces = gRetraces;
    start = now();
    for (int i = 0; i < 12; i++) VIWaitForRetrace();
    double took = now() - start;
    Check("retraces while all wait", took > 0.17 && gRetraces - retraces >= 12);
    usleep(600000);                 // the program was stopped
    retraces = gRetraces;
    for (int i = 0; i < 100; i++) forward &= OSGetTime() >= last;
    Check("a long stop is not made up for", gRetraces - retraces <= 20 && forward);
    stop = true;
}

void Game()
{
    Check("stack of the first thread lies in the arena", InArena(__builtin_frame_address(0)));
    OSInit();
    Priorities();
    Messages();
    MutexesAndCancel();
    SuspendAndJoin();
    Tasks();
    CountedClock();
    RealClock();
    OSResetSystem(0, 0, 0);
    Check("OSResetSystem does not return", false);
}
}

int main(int, char**)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    Check("end of the game", Threads__Run(Game) == GameEnd::kRestart);
    printf(sFailed ? "%d failed\n" : "all good\n", sFailed);
    fflush(stdout);
    _exit(sFailed != 0);
}
