#ifndef PORT_TASK_STACK_H
#define PORT_TASK_STACK_H
// The stack of a task. On the console it lies in Task::buf behind the arguments. The host needs a larger one, which the port has to be told to free.
#include "port/types.h"
struct TaskContext;
extern "C" {
void Task__LoadContext(TaskContext* to);        // second half of Task__SwitchContext, in context_switch.cpp; it does not return
}
#if __GNUC__ >= 3
extern "C" {
void TaskStack__Create(TaskContext* context, void (*entry)());
void TaskStack__Release(TaskContext* context);
}
#define INIT_TASK_STACK(context, entry, stack, stackSize, extraSize) TaskStack__Create(context, entry)
#define FREE_TASK_STACK(context) TaskStack__Release(context)
#else
#define INIT_TASK_STACK(context, entry, stack, stackSize, extraSize) TaskContext__Init(context, entry, stack, stackSize, extraSize)
#define FREE_TASK_STACK(context)
#endif
#endif
