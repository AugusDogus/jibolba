// The calls that hooks.py adds to copies of the game's source. Written in the C++ of the game (gnu++98).
#ifndef TESTS_SCRIPT_HOOKS_H
#define TESTS_SCRIPT_HOOKS_H
#include "port/types.h"
class CActor;
struct ts_Actor;
void ScriptLog__Register(const char* name);                                     // ts_RegisterNative
void ScriptLog__Begin(ts_Actor* ts, int thread, int import, bool exists);       // around the call of a native function
void ScriptLog__End();
void ScriptLog__Pop(ts_Actor* ts, int thread);                                  // before the value leaves the stack
void ScriptLog__PushInt(ts_Actor* ts, int thread, int value);
void ScriptLog__PushFloat(ts_Actor* ts, int thread, float value);
void ScriptLog__Event(const char* what, const char* argument);
void ScriptLog__EventNumber(const char* what, int argument);
void ScriptLog__Open(const char* level);                                        // the archive of a level is about to be loaded
void ScriptLog__Archive();                                                      // it is in the memory
void ScriptLog__Loaded();                                                       // the loading screen ends
void ScriptLog__Update();                                                       // a picture of the level begins
void ScriptLog__OldMemory(CActor* enemy, S32& phase);                           // an enemy is made
S32* ScriptLog__ParticleSeed();                                                 // the two generators that are private to their files
S32* ScriptLog__SwooshSeed();
#endif
