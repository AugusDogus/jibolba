#pragma once
// The threads of the game. They take turns: one runs until it waits, or until it makes one of higher priority ready. A retrace comes when all
// of them wait. The rules are number 1 and 2 of reference/README.md.
struct StackContext;

enum class GameEnd { kFinished, kRestart, kConsoleMenu };       // its main returned, or what it asked OSResetSystem for

// Runs `game` as the first thread, on a stack in the arena, where script cells can name objects on it. Without this call the first thread is
// whatever calls the library first, on the stack of the host. After the return the game cannot go on: leave the program with _exit.
GameEnd Threads__Run(void (*game)());
[[noreturn]] void Threads__Leave(GameEnd end);                  // from any thread, back to the caller of Threads__Run

// Goes on with another stack inside the present thread, and says which one was left: for tasks.
StackContext* Threads__CurrentStack();
void Threads__SwitchStack(StackContext* to);

void Threads__Print();                                          // each thread and what it waits for, to stderr
