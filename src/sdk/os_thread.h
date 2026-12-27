#pragma once
// The threads of the game. They take turns: one runs until it waits, or until it makes one of higher priority ready. A retrace comes when all
// of them wait. The rules are number 1 and 2 of reference/README.md.
struct StackContext;

enum class GameEnd { kFinished, kRestart, kConsoleMenu };       // its main returned, or what it asked OSResetSystem for

// Runs `game` as the first thread, on a stack in the arena, where script cells can name objects on it. Without this call the first thread is
// whatever calls the library first, on the stack of the host. After the return the game cannot go on: leave the program with _exit.
GameEnd Threads__Run(void (*game)());
[[noreturn]] void Threads__Leave(GameEnd end);                  // from any thread, back to the caller of Threads__Run

// Calls the function on the stack of the caller of Threads__Run, the first of the program: for the system's window and graphics, which may need more room than
// a stack of the game has, and on some systems accept no other. It must not wait for a thread of the game.
void Threads__OnHostStack(void (*function)());

// Goes on with another stack inside the present thread, and says which one was left: for tasks.
StackContext* Threads__CurrentStack();
void Threads__SwitchStack(StackContext* to);

// Lets in what is due: a retrace with the real clock (os_time.h), then threads of higher priority. The functions of this library call it, and the game
// does while it loads (LoadIdleCallback). A function of another library that the game calls while it waits, or often, calls it as well.
void Threads__Poll();
void Threads__OnPoll(void (*function)());                       // called at every poll like an interrupt: it must not wait. For the sound
void Threads__WatchGaps(double leastMilliseconds);              // for tests: prints each stretch of this length without a poll; 0 ends it

void Threads__Print();                                          // each thread and what it waits for, to stderr
