#pragma once
// Changing from one stack to another: what the threads (os_thread.cpp) and the tasks (os_task.cpp) of the game are made of. All of them run on one
// thread of the host, one at a time, so the order in which they run is the same on every system and in every run.
struct StackContext;

// A new stack in the game's arena. `entry` runs with the first switch to it and must not return. The name is for messages and is not copied.
StackContext* StackContext__Create(void (*entry)(void*), void* argument, const char* name);
// The stack that the program is running on now, if it is none of ours: that of the host's main().
StackContext* StackContext__OfHost();
// Gives back the memory. What runs on the stack is dropped where it is; it must not be the present one.
void StackContext__Release(StackContext* context);
// Leaves `from`, which has to be the present stack, and goes on where `to` was left.
void StackContext__Switch(StackContext* from, StackContext* to);
