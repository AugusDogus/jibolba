// For tools/compares --nan, loaded into level_run with LD_PRELOAD: counts by place and callers each operation with floats that is invalid, that is, that
// makes a NaN, compares one or turns one into an integer. The processor stops at them; they are let through one by one. Linux on x86-64 only.
#define _GNU_SOURCE
#include <fcntl.h>
#include <link.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>

enum { kRecords = 65536, kDepth = 10, kInvalidMask = 0x80, kFlags = 0x3F, kSingleStep = 0x100 };
typedef struct { uint64_t pc, count, stack[kDepth]; uint8_t code[16]; } Record;      // RECORD in tools/compares

static Record* sRecords;            // the file itself, so that it is complete however the program ends
static uint64_t sBase, sCode, sCodeEnd;

static int FindProgram(struct dl_phdr_info* info, size_t size, void* unused)
{
    sBase = info->dlpi_addr;
    for (int i = 0; i < info->dlpi_phnum; i++)
        if (info->dlpi_phdr[i].p_type == PT_LOAD && info->dlpi_phdr[i].p_flags & PF_X) {
            sCode = sBase + info->dlpi_phdr[i].p_vaddr;
            sCodeEnd = sCode + info->dlpi_phdr[i].p_memsz;
        }
    return 1;                       // the first one is the program
}
static int IsCode(uint64_t pc) { return pc >= sCode && pc < sCodeEnd; }

static void OnInvalid(int signal, siginfo_t* info, void* context)
{
    ucontext_t* c = context;
    uint64_t pc = c->uc_mcontext.gregs[REG_RIP], frame = c->uc_mcontext.gregs[REG_RBP], low = c->uc_mcontext.gregs[REG_RSP], stack[kDepth] = { 0 };
    for (int i = 0; i < kDepth && IsCode(pc); i++) {
        if (frame < low || frame > low + 65536 || frame & 7) break;
        uint64_t caller = ((uint64_t*)frame)[1];
        if (!IsCode(caller)) break;
        stack[i] = caller - sBase;
        low = frame;
        frame = *(uint64_t*)frame;
    }
    uint64_t hash = pc;
    for (int i = 0; i < 4; i++) hash = (hash ^ stack[i]) * 0x9E3779B97F4A7C15ull;
    hash ^= hash >> 32;
    for (int i = 0; IsCode(pc) && i < 64; i++) {
        Record* r = &sRecords[(hash + i) % kRecords];
        if (r->count && (r->pc != pc - sBase || memcmp(r->stack, stack, 4 * sizeof *stack))) continue;
        if (!r->count) {
            r->pc = pc - sBase;
            memcpy(r->stack, stack, sizeof stack);
            memcpy(r->code, (void*)pc, sizeof r->code);
        }
        r->count++;
        break;
    }
    c->uc_mcontext.fpregs->mxcsr = (c->uc_mcontext.fpregs->mxcsr | kInvalidMask) & ~kFlags;
    c->uc_mcontext.gregs[REG_EFL] |= kSingleStep;
}
static void AfterStep(int signal, siginfo_t* info, void* context)
{
    ucontext_t* c = context;
    c->uc_mcontext.fpregs->mxcsr &= ~(kInvalidMask | kFlags);
    c->uc_mcontext.gregs[REG_EFL] &= ~(long long)kSingleStep;
}

__attribute__((constructor)) static void Start(void)
{
    const char* path = getenv("NAN_OUT");
    if (!path) return;
    dl_iterate_phdr(FindProgram, 0);
    int file = open(path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (file < 0 || ftruncate(file, kRecords * sizeof(Record))) _exit(99);
    sRecords = mmap(0, kRecords * sizeof(Record), PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
    if (sRecords == MAP_FAILED) _exit(99);
    stack_t own = { .ss_sp = malloc(65536), .ss_size = 65536 };        // the stacks of the game's threads are small
    sigaltstack(&own, 0);
    struct sigaction action = { .sa_sigaction = OnInvalid, .sa_flags = SA_SIGINFO | SA_ONSTACK };
    sigaction(SIGFPE, &action, 0);
    action.sa_sigaction = AfterStep;
    sigaction(SIGTRAP, &action, 0);
    __builtin_ia32_ldmxcsr(__builtin_ia32_stmxcsr() & ~(kInvalidMask | kFlags));
}
