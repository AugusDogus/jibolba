// The switch of stacks itself comes from minicoro. Only its lowest layer is used (_mco_makectx, _mco_switch): with its coroutines a task could not
// leave the processor to another thread, because a coroutine there always goes back to the one that started it.
#include "os_context.h"
#include "game/functions.h"
#include <stdio.h>
#include <stdlib.h>
#if __has_feature(address_sanitizer)
#include <sanitizer/common_interface_defs.h>
#define START_SWITCH(save, low, size) __sanitizer_start_switch_fiber(save, low, size)
#define FINISH_SWITCH(saved, low, size) __sanitizer_finish_switch_fiber(saved, low, size)
#else
#define START_SWITCH(save, low, size)
#define FINISH_SWITCH(saved, low, size)
#endif
#define MINICORO_IMPL
#define MCO_API static
#define MCO_NO_MULTITHREAD
#define MCO_NO_DEFAULT_ALLOCATOR
#define MCO_NO_DEBUG
#include "third_party/minicoro.h"
#if !defined(MCO_USE_ASM) && !defined(MCO_USE_UCONTEXT)
#error "minicoro has neither assembly nor ucontext for this system. StackContext needs a switch of its own here."
#endif

enum { kStackSize = 256 * 1024 };

struct StackContext {
    _mco_ctxbuf registers;
    mco_coro start;                 // only its `func` and `user_data` are used
    void (*entry)(void*);
    char* low;                      // the lowest address of the stack; for that of the host known only to the sanitizer
    size_t size;
    void* fakeStack;                // the sanitizer's, while another stack runs
};
static StackContext* sLeft;         // the one that the last switch came from

// The first thing on every stack after a switch to it.
static void Arrive(StackContext* self)
{
    const void* low = 0;
    size_t size = 0;
    FINISH_SWITCH(self->fakeStack, &low, &size);
    if (!sLeft->low && low) { sLeft->low = (char*)low; sLeft->size = size; }
}

static void Begin(mco_coro* start)
{
    StackContext* self = (StackContext*)start->user_data;
    Arrive(self);
    self->entry(start->storage);
    fprintf(stderr, "The first function of a stack has returned.\n");
    abort();
}

StackContext* StackContext__Create(void (*entry)(void*), void* argument, const char* name)
{
    StackContext* context = (StackContext*)calloc(1, sizeof(StackContext));
    context->entry = entry;
    context->low = (char*)MemAlloc(kStackSize, 16);
    context->size = kStackSize;
    context->start.func = Begin;
    context->start.user_data = context;
    context->start.storage = (unsigned char*)argument;
    if (!context->low || _mco_makectx(&context->start, &context->registers, context->low, context->size) != MCO_SUCCESS) {
        fprintf(stderr, "There is no stack for %s: the arena is full, or the system refused the context.\n", name);
        abort();
    }
#if defined(__x86_64__) && defined(MCO_USE_ASM)
    *(void**)context->registers.rsp = 0;        // nobody called the first function: whoever walks up the stack for a report stops here
#endif
    return context;
}

StackContext* StackContext__OfHost() { return (StackContext*)calloc(1, sizeof(StackContext)); }

void StackContext__Release(StackContext* context)
{
    MemFree(context->low);
    free(context);
}

void StackContext__Switch(StackContext* from, StackContext* to)
{
    sLeft = from;
    START_SWITCH(&from->fakeStack, to->low, to->size);
    _mco_switch(&from->registers, &to->registers);
    Arrive(from);
}
