// What Linux, macOS, Android and iOS have in common: the terminal, the log, the lock, and what happens when the program dies.
#include "platform.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <TargetConditionals.h>
extern "C" int _NSGetExecutablePath(char* buffer, uint32_t* size);
#endif
#if !defined(__ANDROID__) && !(defined(__APPLE__) && TARGET_OS_IPHONE)
#include <execinfo.h>
#include <spawn.h>
#define CAN_START_PROGRAMS 1
#endif
extern char** environ;

#ifdef CAN_START_PROGRAMS
namespace {
std::string sSelf;
std::vector<std::string> sArguments;
std::vector<char*> sArgumentPointers;

std::string FindSelf()
{
    char path[4096];
#ifdef __APPLE__
    uint32_t size = sizeof(path);
    return _NSGetExecutablePath(path, &size) ? "" : path;
#else
    ssize_t length = readlink("/proc/self/exe", path, sizeof(path));
    return length > 0 && length < (ssize_t)sizeof(path) ? std::string(path, length) : "";
#endif
}

// The program's own arguments for exec and posix_spawn. They have to be there before anything goes wrong.
void Prepare(const std::vector<std::string>& arguments)
{
    if (sSelf.empty()) sSelf = FindSelf();
    sArguments = arguments;
    sArguments.insert(sArguments.begin(), sSelf);
    sArgumentPointers.clear();
    for (std::string& argument : sArguments) sArgumentPointers.push_back(argument.data());
    sArgumentPointers.push_back(0);
}

void Print(const char* text) { (void)!write(2, text, strlen(text)); }
void PrintNumber(unsigned long long number, int base)
{
    char digits[24], *p = digits + sizeof(digits);
    *--p = 0;
    do *--p = "0123456789abcdef"[number % base]; while (number /= base);
    Print(p);
}

// Nothing here may take memory or a lock: the program may have died with the lock in its hand.
void OnSignal(int number, siginfo_t* info, void*)
{
    static volatile sig_atomic_t dying;
    if (__atomic_exchange_n(&dying, 1, __ATOMIC_SEQ_CST)) { for (;;) pause(); }     // another thread died first and is already here
    Print("\nThe program has died: signal ");
    PrintNumber(number, 10);
    if (number != SIGABRT) {
        Print(", address 0x");
        PrintNumber((unsigned long long)info->si_addr, 16);
    }
    Print("\n");
    void* calls[48];
    backtrace_symbols_fd(calls, backtrace(calls, 48), 2);
    if (sArgumentPointers.size() > 1 && !sSelf.empty()) {
        posix_spawnattr_t attributes;
        sigset_t none;
        sigemptyset(&none);
        posix_spawnattr_init(&attributes);
        posix_spawnattr_setsigmask(&attributes, &none);
        posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSIGMASK);
        pid_t child;
        posix_spawn(&child, sSelf.c_str(), 0, &attributes, sArgumentPointers.data(), environ);
    }
    signal(number, SIG_DFL);        // and now the way of the system, with its own report
    raise(number);
    sigset_t all;
    sigfillset(&all);
    sigprocmask(SIG_UNBLOCK, &all, 0);
}
}
#endif

namespace platform {
std::vector<std::string> Arguments(int argc, char** argv) { return argc > 1 ? std::vector<std::string>(argv + 1, argv + argc) : std::vector<std::string>(); }

bool HasTerminal() { return isatty(2); }

bool PrintInto(const std::string& file)
{
    int to = open(file.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    if (to < 0) return false;
    fflush(stdout);
    fflush(stderr);
    bool good = dup2(to, 1) >= 0 && dup2(to, 2) >= 0;
    close(to);
    setvbuf(stdout, 0, _IOLBF, 0x1000);     // or a crash takes the last lines with it
    return good;
}

bool LockFile(const std::string& file)
{
    int handle = open(file.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    return handle < 0 || !flock(handle, LOCK_EX | LOCK_NB) || errno != EWOULDBLOCK;     // a file system without locks stops nobody
}

#ifdef __linux__
int ThisThread() { return open("/proc/thread-self/schedstat", O_RDONLY | O_CLOEXEC); }
ThreadTimes TimesOf(int thread)
{
    ThreadTimes times;
    char text[96];
    const ssize_t length = thread < 0 ? 0 : pread(thread, text, sizeof(text) - 1, 0);
    if (length > 0) {
        text[length] = 0;
        long long ran, waited;
        if (sscanf(text, "%lld %lld", &ran, &waited) == 2) times.ran = ran, times.waited = waited;
    }
    rusage usage;
    if (!getrusage(RUSAGE_THREAD, &usage)) times.pages = usage.ru_majflt;
    return times;
}
#else
int ThisThread() { return -1; }
ThreadTimes TimesOf(int) { return {}; }
#endif

double Load()
{
#ifdef __ANDROID__
    return -1;
#else
    double load;
    return getloadavg(&load, 1) == 1 ? load : -1;
#endif
}

std::string TimeAndSystem()
{
    char text[64] = "";
    time_t now = time(0);
    if (const tm* t = localtime(&now)) strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", t);
    utsname system;
    if (uname(&system)) return text;
    return std::string(text) + ", " + system.sysname + " " + system.release + " " + system.machine;
}

void OnCrash([[maybe_unused]] const std::vector<std::string>& arguments)
{
#ifdef CAN_START_PROGRAMS
    Prepare(arguments);
    if (arguments.empty()) sArgumentPointers.clear();       // nobody to tell; without arguments the game itself would start
    void* call;
    backtrace(&call, 1);            // the first call loads a library, which must not happen later
    // The game's stacks are small, and a full one has no room for the function above.
    static char stack[64 << 10];
    stack_t own = {};
    own.ss_sp = stack;
    own.ss_size = sizeof(stack);
    sigaltstack(&own, 0);
    struct sigaction action = {};
    action.sa_sigaction = OnSignal;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigfillset(&action.sa_mask);
    for (int number : { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGABRT }) sigaction(number, &action, 0);
#endif
}

void StartAgain([[maybe_unused]] const std::vector<std::string>& arguments)
{
#ifdef CAN_START_PROGRAMS
    Prepare(arguments);
    if (!sSelf.empty()) execv(sSelf.c_str(), sArgumentPointers.data());
#endif
}
}
