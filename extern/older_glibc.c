/* What the prebuilt Dawn, made on a newer Linux, asks of the C library and what the older one in LINUX_SYSROOT (glibc 2.28) does not have.
   Hidden, so that no library of the player's system meets these in place of its own. */
#include <pthread.h>
#include <stdlib.h>
#include <time.h>
#pragma GCC visibility push(hidden)

/* glibc 2.38: the same, but for binary numbers (0b101), which no caller expects */
long __isoc23_strtol(const char* text, char** end, int base) { return strtol(text, end, base); }
long long __isoc23_strtoll(const char* text, char** end, int base) { return strtoll(text, end, base); }
unsigned long __isoc23_strtoul(const char* text, char** end, int base) { return strtoul(text, end, base); }
unsigned long long __isoc23_strtoull(const char* text, char** end, int base) { return strtoull(text, end, base); }

/* glibc 2.32: 0 is always right, it only makes the counters of std::shared_ptr atomic */
char __libc_single_threaded = 0;

/* glibc 2.30. Before that the C++ library did the same: it waits by the clock that the condition was made with. */
int pthread_cond_clockwait(pthread_cond_t* condition, pthread_mutex_t* mutex, clockid_t clock, const struct timespec* until)
{
    struct timespec there, here;
    clock_gettime(clock, &there);
    clock_gettime(CLOCK_REALTIME, &here);
    here.tv_sec += until->tv_sec - there.tv_sec;
    here.tv_nsec += until->tv_nsec - there.tv_nsec;
    if (here.tv_nsec < 0) here.tv_nsec += 1000000000, here.tv_sec--;
    if (here.tv_nsec >= 1000000000) here.tv_nsec -= 1000000000, here.tv_sec++;
    return pthread_cond_timedwait(condition, mutex, &here);
}
