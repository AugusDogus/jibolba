#include "game/functions.h"
#include "game/actor.h"
#include "sdk/vi.h"
#include "old_memory.h"
#include "script_log.h"
#include <map>
#include <stdlib.h>

namespace {
std::map<int, int> sPhases;
int sFrom;
}

std::string OldMemory__Set(const char* list, int retrace)
{
    sFrom = retrace;
    for (const char* p = list; *p;) {
        char* end;
        int serial = strtol(p, &end, 10), phase = -1;
        if (end == p) return std::string("--old-memory wants numbers, not ") + p;
        if (*end == '=') phase = strtol(end + 1, &end, 10);
        if (*end && *end != ',') return std::string("--old-memory wants numbers, not ") + end;
        sPhases[serial] = phase;
        p = *end ? end + 1 : end;
    }
    return "";
}

void ScriptLog__OldMemory(CActor* enemy, S32& phase)
{
    if (phase != 0 || gRetraces < sFrom) return;
    if (auto old = sPhases.find(enemy->serial); old != sPhases.end()) phase = old->second;
}
