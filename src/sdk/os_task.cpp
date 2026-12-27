// The stacks of the tasks (src/game/engine/task.cpp). A task runs inside the thread that calls Task__UpdateAll, on a stack of its own. The memory that the
// game gives it, Task::buf, only holds its arguments.
#include "port/task_stack.h"
#include "game/functions.h"
#include "game/list.h"
#include "os_context.h"
#include "os_thread.h"
#include <stdio.h>
#include <stdlib.h>

// Outside of a switch, TaskContext::frame is the StackContext; it is no address on a stack as on the console.
static StackContext* StackOf(TaskContext* context) { return (StackContext*)(void*)context->frame; }

static void TaskMain(void* entry)
{
    ((void (*)())entry)();
    fprintf(stderr, "A task has ended without Task__Exit.\n");
    abort();
}

extern "C" {
void TaskStack__Create(TaskContext* context, void (*entry)())
{
    context->stackTop = 0;
    context->frame = (S32*)(void*)StackContext__Create(TaskMain, (void*)entry, "a task");
}
void TaskStack__Release(TaskContext* context)
{
    if (StackOf(context) == Threads__CurrentStack()) {
        fprintf(stderr, "A task has freed itself. It has to end with Task__Exit.\n");
        abort();
    }
    StackContext__Release(StackOf(context));
    context->frame = 0;
}
void Task__SwitchContext(TaskContext* to, TaskContext* from)
{
    from->frame = (S32*)(void*)Threads__CurrentStack();
    Threads__SwitchStack(StackOf(to));
}
// For Task__Exit: the present task never goes on. Task__UpdateAll frees its stack.
void Task__LoadContext(TaskContext* to) { Threads__SwitchStack(StackOf(to)); }
}
