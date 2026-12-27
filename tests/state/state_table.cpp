// Reads the table of layouts.py.
#include "state_table.h"
#include "port/arena.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool StateTable::Read(const char* path)
{
    FILE* f = fopen(path, "r");
    if (!f) { fprintf(stderr, "The table of classes %s cannot be read: %s. tests/state/check.sh makes it.\n", path, strerror(errno)); return false; }
    types.assign(1, StateType());
    char line[4096];
    AddrBits moved = 0;
    struct Place { char kind; U32 there; AddrBits here; int type; std::string unit, name; };
    std::vector<Place> places;
    while (fgets(line, sizeof line, f)) {
        std::vector<char*> w;
        for (char* p = strtok(line, "\t\n"); p; p = strtok(0, "\t\n")) w.push_back(p);
        auto n = [&](size_t i) { return i < w.size() ? strtoll(w[i], 0, 10) : 0; };
        StateType& t = types.back();
        switch (w[0][0]) {
        case 'T': {
            types.push_back(StateType());
            StateType& t = types.back();
            if ((size_t)n(1) != types.size() - 1) { fprintf(stderr, "%s: type %s is out of order.\n", path, w[1]); fclose(f); return false; }
            std::string k = w[2];
            if (k == "int" || k == "float" || k == "char") { t.kind = k == "int" ? StateType::kInt : k == "char" ? StateType::kChar : StateType::kFloat; t.there = n(3); t.here = n(4); }
            else if (k == "pointer") { t.kind = StateType::kPointer; t.there = 4; t.here = 8; t.to = n(3); }
            else if (k == "wide") { t.kind = StateType::kWide; t.there = 4; t.here = 8; }
            else if (k == "code") { t.kind = StateType::kCode; t.there = 4; t.here = 8; }
            else if (k == "cell") { t.kind = StateType::kCell; t.there = t.here = 4; }
            else if (k == "member") { t.kind = StateType::kMember; t.there = 8; t.here = 16; }
            else if (k == "array") { t.kind = StateType::kArray; t.count = n(3); t.to = n(4); }
            else {
                t.kind = k == "union" ? StateType::kUnion : StateType::kStruct;
                t.there = n(3); t.here = n(4); t.vtableThere = n(5); t.vtableHere = n(6); t.value = n(7); t.name = w[8];
            }
            break;
        }
        case 'M': t.members.push_back({ (U32)n(1), (U32)n(2), (int)n(3), 0, 0, 0, 0, strdup(w[4]) }); break;
        case 'F': t.members.push_back({ (U32)n(1), (U32)n(4), 0, (U8)n(6), (U8)n(2), (U8)n(3), (U8)n(5), strdup(w[7]) }); break;
        case 'V': places.push_back({ 'V', (U32)n(1), (AddrBits)n(2), (int)n(3), w[4], w[5] }); break;
        case 'X': case 'C': places.push_back({ w[0][0], (U32)n(1), (AddrBits)n(2), (int)n(3), "", w[0][0] == 'C' ? w[3] : "" }); break;
        case 'K': places.push_back({ 'K', 0, (AddrBits)n(1), (int)n(2), "", "" }); break;
        case 'B': moved = (AddrBits)gArena - (AddrBits)n(1); break;
        }
    }
    fclose(f);
    // the sizes of arrays, whose elements may come later in the table
    for (int again = 1; again;) {
        again = 0;
        for (StateType& t : types)
            if (t.kind == StateType::kArray && !t.there && t.count && types[t.to].there) { t.there = t.count * types[t.to].there; t.here = t.count * types[t.to].here; again = 1; }
    }
    for (const Place& p : places) {
        char* here = p.here ? (char*)(p.here + moved) : 0;
        if (p.kind == 'V') variables.push_back({ p.there, here, p.type, p.unit, p.name });
        else if (p.kind == 'K') records[here] = p.type;
        else if (p.kind == 'C') { codeThere[p.there] = p.name; code.insert({ p.there, here }); }
        else { classThere[p.there] = p.type; if (here) classHere[here + 16] = p.type; }     // 16: offset to the top and type come first
    }
    return true;
}

const StateVariable* StateTable::Find(const char* name) const
{
    for (const StateVariable& v : variables) if (v.name == name) return &v;
    return 0;
}

int StateTable::Place(int type, const char* member) const
{
    for (const StateMember& m : types[type].members) if (!strcmp(m.name, member)) return m.there;
    for (const StateMember& m : types[type].members) if (m.name[0] == '<') { int at = Place(m.type, member); if (at >= 0) return m.there + at; }
    return -1;
}
