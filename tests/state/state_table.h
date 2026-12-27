// The table that layouts.py writes: the types of the game with the places of their members on the console and here.
#pragma once
#include "port/types.h"
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

typedef unsigned long long U64;

struct StateMember {
    U32 there, here;                    // place in the class
    int type;                           // of a bit field: 0
    U8 bits, wordSize, shiftThere, shiftHere;
    const char* name;
};
struct StateType {
    enum Kind { kNone, kInt, kFloat, kChar, kPointer, kWide, kCell, kMember, kCode, kArray, kStruct, kUnion } kind = kNone;
    U32 there = 0, here = 0;            // sizes
    int to = 0;                         // of a pointer or an array
    U32 count = 0;
    int vtableThere = -1, vtableHere = -1;
    bool value = false;                 // numbers that belong together, such as a vector
    std::string name;
    std::vector<StateMember> members;
};
struct StateVariable { U32 there; char* here; int type; std::string unit, name; };

struct StateTable {
    std::vector<StateType> types;
    std::vector<StateVariable> variables;
    std::unordered_map<U32, int> classThere;            // of a vtable
    std::unordered_map<const char*, int> classHere;     // of the place an object points to
    std::unordered_map<U32, std::string> codeThere;
    std::unordered_multimap<U32, const char*> code;     // the bodies here of a function there
    std::unordered_map<const void*, int> records;       // member lists of the converter

    bool Read(const char* path);                        // false: said why on stderr
    const StateVariable* Find(const char* name) const;
    int Place(int type, const char* member) const;      // on the console, also of a member of a base class; -1 if there is none
};
