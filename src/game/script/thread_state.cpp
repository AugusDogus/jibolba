// Saving and restoring the script threads of an actor. Pointers in the variables are replaced by ids while the state is copied.
#include "game/functions.h"
#include "game/actor.h"
#include "game/actor_mgr.h"
#include "game/script.h"
#include "port/save_order.h"

extern "C" {
// Bytes up to the next multiple of 16.
static inline int AlignPadding(int size) { return ((size ^ 0xF) + 1) & 0xF; }

// Whether the pointer is an actor of the stage; it may be any value.
int CActorMgr__ContainsActor(void* actor) {
    ActorListNode* n = (ActorListNode*)gActorMgr;   // one variable for both pointers, or the code differs
    CActorMgr* mgr = (CActorMgr*)n;
    n = mgr->all.head;
    while (n) {
        if (n->actor == actor) return 1;
        n = mgr->all.Next(n);
    }
    return 0;
}

// Save value of an object of the level database, 0 when it is none.
int Database__GetObjectSaveValue(void* object) { return Database__GetInstanceId((Instance*)object); }

// The actor with a save key, 0 when there is none.
CActor* CActorMgr__FindBySaveKey(int saveKey) {
    for (ActorListNode* n = gActorMgr->all.Next(0); n; n = gActorMgr->all.Next(n)) {
        if (n->actor->saveKey == saveKey) return n->actor;
    }
    return 0;
}

// Whether the actor has any script thread.
int AnimScript__HasThreads(ts_Actor* ts) {
    int found = 0;
    for (int i = 0; i < TS_THREAD_COUNT; i++) {
        if (ts->threads[i]) found = 1;
    }
    return found;
}

// Marks a thread as part of the save data.
void AnimScript__SetThreadSaved(ts_Actor* ts, int thread, int saved) {
    ts_Thread* t = ts->threads[thread];
    if (t) t->saved = saved;
}

GFN(int, gSaveExclusionTest, (CActor*)) = 0;

// Sets the test for actors that must not be saved by reference.
void AnimScript__SetSaveExclusionTest(int (*isExcluded)(CActor*)) { gSaveExclusionTest = isExcluded; }

// Replaces the object pointers among the variables by ids (toIds) or the ids by pointers.
void AnimScript__ConvertVariableReferences(ts_Actor* ts, int thread, int toIds) {
    ts_Thread* t = ts->threads[thread];
    if (!t) return;
    for (unsigned i = 0; i < t->script->varCount; i++) {
        if (toIds) {
            int type = t->varTypes[i];
            if (type == TS_INT) {
#if __GNUC__ >= 3
                // Actors and instances lie in the heap. The variable can hold any number: one that looks like a cell for another place is none.
                if (*(U32*)&t->vars[i] - kCellHeap >= kArenaSize) continue;
#endif
                CActor* actor = PORT_CELL(CActor, t->vars[i]);
                if (CActorMgr__ContainsActor(actor)) {
                    t->varTypes[i] = TS_SAVED_ACTOR;
                    S32 key = actor->saveKey;
                    *(S32*)&t->vars[i] = key;
                    if (gSaveExclusionTest && gSaveExclusionTest(actor)) {
                        t->varTypes[i] = type;
                        t->vars[i] = 0.0f;
                    }
                } else {
                    int value = Database__GetObjectSaveValue(actor);
                    if (value) {
                        t->varTypes[i] = TS_SAVED_OBJECT;
                        *(S32*)&t->vars[i] = value;
                    }
                }
            }
        } else if (t->varTypes[i] == TS_SAVED_ACTOR) {
            F32* vars = t->vars;
            int key = *(S32*)&vars[i];
            t->varTypes[i] = TS_INT;
            PORT_SET_CELL(CActor, vars[i], CActorMgr__FindBySaveKey(key));
        } else if (t->varTypes[i] == TS_SAVED_OBJECT) {
            F32* vars = t->vars;
            int value = *(S32*)&vars[i];
            t->varTypes[i] = TS_INT;
            PORT_SET_CELL(Instance, vars[i], Database__FindInstanceById(value));
        }
    }
}

// Turns the return addresses on the call stack into offsets from the start of the code.
void AnimScript__MakeStackRelative(int code, ts_Thread* t) {
    S32* stack = t->callStack;
    for (int i = t->callSp; i >= 0; i--) stack[i] -= code;
}

void AnimScript__MakeStackAbsolute(int code, ts_Thread* t) {
    S32* stack = t->callStack;
    for (int i = t->callSp; i >= 0; i--) stack[i] = code + stack[i];
}

#if __GNUC__ >= 3
// Turns one saved thread into the other order: its head, and the cells of its state, which are in the order in which AnimScript__CreateThread lays them out.
static void TurnThread(SavedThread* saved, const ts_Script* script)
{
    S32* cells = (S32*)saved->state;
    SaveOrder__Turn(saved, SaveLayout<SavedThread>::kRuns);
    SaveOrder__TurnWords(cells, script->varCount);
    cells += script->varCount + (script->varCount + 3) / 4;             // behind the types, one byte for each
    SaveOrder__TurnWords(cells, script->stackSize);
    cells += script->stackSize + (script->stackSize + 3) / 4;
    SaveOrder__TurnWords(cells, script->callDepth);
}

// Addresses in the cells mean nothing in another run of the program; on the console they are already others after another way into the same level. So a record for the card
// has these instead, all of them places that the console can read without harm. The record of a checkpoint is used in the same level only and keeps the cells as they are.
enum {
    kFileEmptyText = 0x80000006u,       // a text without letters: there the console has the number of the disc, 0
    kFileAddress = 0x80000080u,         // any other address
    kFileText = 0x80000100u,            // + the place in ts_Script::stringText
    kConsoleProgram = 0x80003100u, kConsoleMemoryEnd = 0x81800000u, kConsoleVirtual = 0x7E000000u, kConsoleVirtualEnd = 0x7EC00000u
};
int gSaveKeepsAddresses = 0;            // SaveGame sets it for the record of a checkpoint

static U32 TextSize(const ts_Script* script)
{
    U32 size = 0;
    for (U32 i = 0; i < script->stringCount; i++) {
        const char* text = PORT_CELL(char, script->strings[i]);
        U32 end = text + strlen(text) + 1 - script->stringText;
        if (end > size) size = end;
    }
    return size;
}
static void CellsToFile(const ts_Script* script, U32* cells, U8* types, int count)
{
    for (int i = 0; i < count; i++) {
        U32 cell = cells[i];
        if (types[i] == TS_HEAP_STRING) cells[i] = 0;                               // the text itself follows the state
        if (types[i] == TS_INT && SaveCell__IsAddress(cell)) cells[i] = kFileAddress;
        if ((types[i] != TS_STRING && types[i] != TS_TEMP_STRING) || !cell) continue;
        types[i] = TS_STRING;                                                       // nobody would free the copy that a load makes
        const char* text = PORT_PTR(char, cell);
        if (script->stringText && (AddrBits)text - (AddrBits)script->stringText < TextSize(script)) cells[i] = kFileText + (U32)(text - script->stringText);
        else if (cell >= kCellOutside && !*text) cells[i] = kFileEmptyText;         // a constant of the program; only those can be read safely
        else cells[i] = kFileAddress;
    }
}
// `now`: what the variables hold since the level was loaded, 0 for the stack. A script that needs more has an entry that runs after its state was restored.
static void CellsFromFile(const ts_Script* script, U32* cells, const U8* types, int count, const U32* now, const U8* nowTypes)
{
    static char empty[1];
    for (int i = 0; i < count; i++) {
        U32 cell = cells[i], fresh = now && nowTypes[i] == types[i] ? now[i] : 0;
        if (types[i] == TS_STRING && cell) {
            if (script->stringText && cell - kFileText < TextSize(script)) cells[i] = ScriptCell__From(script->stringText + (cell - kFileText));
            else cells[i] = cell != kFileEmptyText && fresh ? fresh : ScriptCell__From(empty);
        }
        if (types[i] == TS_INT && (cell == kFileAddress || (cell >= kConsoleProgram && cell < kConsoleMemoryEnd) || (cell >= kConsoleVirtual && cell < kConsoleVirtualEnd)))
            cells[i] = SaveCell__IsAddress(fresh) ? fresh : 0;
    }
}
// The stack comes behind the variables and their types.
static U32* StackOf(char* state, const ts_Script* script) { return (U32*)state + script->varCount + (script->varCount + 3) / 4; }
#endif

// Writes the running threads that are marked as saved. Returns their bit mask.
unsigned AnimScript__SaveState(ts_Actor* ts, SavedThread* out) {
    static F32 vars[200];           // copy of the variables while they are written
    unsigned mask = 0;
    for (int i = 0; i < TS_THREAD_COUNT; i++) {
        ts_Thread* t = 0;
        if (ts->threads[i] && ts->threads[i]->pc) t = ts->threads[i];
        if (!t) continue;
#if __GNUC__ >= 3
        if (t->script->varCount)        // without variables both pointers are null
#endif
        memcpy(vars, t->vars, t->script->varCount * 4);
        AnimScript__ConvertVariableReferences(ts, i, 1);
        if (t->saved) {
            int code = ts->threads[i] ? (int)(ScriptBits)ts->threads[i]->script->code : 0;
            mask |= 1 << i;
            out->callSp = t->callSp;
            out->sp = t->sp;
            out->stateSize = t->stateSize;
            out->stringSize = t->stringSize;
            if (t->pc) {
                out->pcOffset = (int)(ScriptBits)t->pc - code;
#if __GNUC__ >= 3
                out->nextOpcode = 0;            // read by nobody, and a thread at the end of its code has none
#else
                out->nextOpcode = *t->pc;
#endif
            }
            out->scriptFlags = ts->scriptFlags;
            out->preRestoreEntry = t->preRestoreEntry;
            out->postRestoreEntry = t->postRestoreEntry;
            // The unused parts of the stacks are cleared.
            int k;
            for (k = t->callSp + 1; k < t->script->callDepth; k++) t->callStack[k] = 0;
            for (k = t->sp + 1; k < t->script->stackSize; k++) {
                U8* types = t->stackTypes;
                F32* stack = t->stack;
                types[k] = TS_NONE;
                stack[k] = 0.0f;
            }
            AnimScript__MakeStackRelative(code, t);
            out->label = t->label;
            out->ticksLeft = t->ticksLeft;
            out->condition = t->condition;
            out->flags = t->flags;
            out->source = t->source;
            memcpy(out->state, t->state, t->stateSize);
            AnimScript__MakeStackAbsolute(code, t);
#if __GNUC__ >= 3
            if (!gSaveKeepsAddresses) {
                const ts_Script* script = t->script;
                U32* stack = StackOf(out->state, script);
                CellsToFile(script, (U32*)out->state, (U8*)out->state + 4 * script->varCount, script->varCount);
                CellsToFile(script, stack, (U8*)(stack + script->stackSize), t->sp + 1);
            }
#endif
            if (t->stringSize) {
                char* p = (char*)out + (t->stateSize + kSavedThreadHeader);
                for (unsigned v = 0; v < t->script->varCount; v++) {
                    if (t->varTypes[v] == TS_HEAP_STRING) {
                        char* text = PORT_CELL(char, t->vars[v]);
                        unsigned size = strlen(text) + 1;
                        for (unsigned c = 0; c < size; c++) *p++ = *text++;
                    }
                }
            }
            int extra = t->stringSize + kSavedThreadHeader;
            int size = t->stateSize + extra;
            size += AlignPadding(size);
#if __GNUC__ >= 3
            TurnThread(out, t->script);
#endif
            out = (SavedThread*)((char*)out + size);
        }
        AnimScript__ConvertVariableReferences(ts, i, 0);
#if __GNUC__ >= 3
        if (t->script->varCount)
#endif
        memcpy(t->vars, vars, t->script->varCount * 4);
    }
    return mask;
}

void AnimScript__FreeStringVars(ts_Thread* t) {
    if (!t->script->varCount) return;
    for (unsigned i = 0; i < t->script->varCount; i++) {
        if (t->varTypes[i] == TS_HEAP_STRING) MemFree(PORT_CELL(void, t->vars[i]));
    }
}

// Allocates the string variables again and fills them from the save data.
void AnimScript__RestoreStringVars(ts_Thread* t, SavedThread* saved) {
    if (t->script->varCount && t->stringSize) {
        char* p = (char*)saved + (t->stateSize + kSavedThreadHeader);
        for (unsigned i = 0; i < t->script->varCount; i++) {
            if (t->varTypes[i] == TS_HEAP_STRING) {
                int size = strlen(p) + 1;
                char* text = (char*)MemAlloc(size, 8);
                strcpy(text, p);
                p += size;
                t->vars[i] = PORT_BITS(text);
            }
        }
    }
}

// Reads the threads of the mask that AnimScript__SaveState returned. Returns the number of bytes read.
int AnimScript__RestoreState(ts_Actor* ts, SavedThread* saved, unsigned mask) {
    int total = 0;
    for (int i = 0; i < TS_THREAD_COUNT; i++) {
        ts_Thread* t = ts->threads[i];
#if __GNUC__ >= 3
        if (!(mask & (1 << i))) continue;
        int stateSize = CARD_WORD(saved->stateSize), bytes = stateSize + (int)CARD_WORD(saved->stringSize) + kSavedThreadHeader;
        bytes += AlignPadding(bytes);
        if (!t || !t->saved || t->stateSize != stateSize) {         // the console reads this thread into the next one
            saved = (SavedThread*)((char*)saved + bytes);
            total += bytes;
            continue;
        }
        SavedThread* turned = saved;
        TurnThread(turned, t->script);
#endif
        if (t && t->saved && (mask & (1 << i))) {
            int code = (int)(ScriptBits)t->script->code;
            t->callSp = saved->callSp;
            t->sp = saved->sp;
            t->stateSize = saved->stateSize;
            t->stringSize = saved->stringSize;
            t->preRestoreEntry = saved->preRestoreEntry;
            t->postRestoreEntry = saved->postRestoreEntry;
            if (t->pc) t->pc = PORT_PTR(S32, code + saved->pcOffset);
            t->ticksLeft = saved->ticksLeft;
            t->condition = saved->condition;
            t->label = saved->label;
            t->flags = saved->flags;
            ts->scriptFlags = saved->scriptFlags;
            AnimScript__FreeStringVars(t);
#if __GNUC__ >= 3
            U32 now[200];
            U8 nowTypes[200];
            U32 numVars = t->script->varCount;
            if (numVars) { memcpy(now, t->vars, 4 * numVars); memcpy(nowTypes, t->varTypes, numVars); }
#endif
            memcpy(t->state, saved->state, t->stateSize);
#if __GNUC__ >= 3
            if (!gSaveKeepsAddresses) {
                CellsFromFile(t->script, (U32*)t->vars, t->varTypes, numVars, now, nowTypes);
                CellsFromFile(t->script, (U32*)t->stack, t->stackTypes, t->sp + 1, 0, 0);
            }
#endif
            AnimScript__RestoreStringVars(t, saved);
            AnimScript__MakeStackAbsolute(code, t);
            int extra = t->stringSize + kSavedThreadHeader;
            int size = t->stateSize + extra;
            size = size + AlignPadding(size);
            saved = (SavedThread*)((char*)saved + size);
            total += size;
#if __GNUC__ >= 3
            TurnThread(turned, t->script);
#endif
            AnimScript__ConvertVariableReferences(ts, i, 0);
        }
    }
    return total;
}

void AnimScript__SetPreRestoreEntryPoint(ts_Actor* ts, int thread, int entry) {
    ts_Thread* t = ts->threads[thread];
    if (t) t->preRestoreEntry = entry;
}

void AnimScript__SetPostRestoreEntryPoint(ts_Actor* ts, int thread, int entry) {
    ts_Thread* t = ts->threads[thread];
    if (t) t->postRestoreEntry = entry;
}

// Entry of the script that is called before its state is restored, -1 for none.
int AnimScript__GetPreRestoreEntryPoint(ts_Actor* ts, int thread) {
    ts_Thread* t = ts->threads[thread];
    if (t) return t->preRestoreEntry;
    return -1;
}

int AnimScript__GetPostRestoreEntryPoint(ts_Actor* ts, int thread) {
    ts_Thread* t = ts->threads[thread];
    if (t) return t->postRestoreEntry;
    return -1;
}

}
