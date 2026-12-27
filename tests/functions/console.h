#pragma once
// The console's program (main.dol) in the interpreter of the older app (runtime/src/ppc.h): single functions of it can be called.
// Everything in its memory is big-endian. Memory for a call: kBlocks for what the test hands over, kHeap for what the program allocates. Both lie
// where the console has nothing, between its virtual heap and its main memory.
namespace Console {
enum : unsigned { kBlocks = 0x7F000000, kBlocksEnd = 0x7F800000, kHeap = 0x7F800000, kHeapEnd = 0x7FF00000 };
enum Rounding {
    kNearest,                       // as on the console
    kUpward, kDownward, kTowardZero,
    kUnfused                        // a * b + c rounds the product, as the game does here
};

struct CallInfo {
    unsigned address;
    unsigned words[8];              // r3 to r10
    int wordCount;
    unsigned stack[16];             // what the registers have no room for, in the order of the arguments
    int stackCount;
    double floats[8];               // f1 to f8
    int floatCount;
    Rounding rounding;              // of all its arithmetic
    unsigned result[2];             // r3, r4
    double floatResult;             // f1
    char error[160];                // empty if the function returned
};

// Loads the program and runs its global constructors. symbols: config/G2FE78/symbols.txt of tak2. Prints what is wrong and returns false if it cannot.
bool Open(const char* dol, const char* symbols);
// Takes a memory image of the reference (reference/README.md) for its memory, for functions that need a level. From then on what calls change outside
// of kBlocks and kHeap is undone by Undo.
bool LoadMemory(const char* image);
bool HasLevel();
void Undo();
unsigned Address(const char* name);                 // 0 if there is no such symbol
const char* NameAt(unsigned address);               // the symbol that begins there, or 0
unsigned char* Memory(unsigned address);            // valid for 0x7E000000 to 0x81800000
bool IsMemory(unsigned address);
void Run(CallInfo& call);
void ResetHeap();                                   // forgets all that was allocated
unsigned HeapEnd();                                 // the next allocation comes behind it
void SetHeapEnd(unsigned end);
unsigned AllocationSize(unsigned address);          // 0 if nothing was allocated at that address
bool IsFree(unsigned address);                      // whether the program has freed it, since ResetHeap
}
