#pragma once
// A line of state for each retrace, in the terms of the reference (reference/README.md, state.tsv).
#include "game/avatar.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/random.h"
#include "game/world.h"
#include "clib/rand.h"
#include "sdk/vi.h"
#include <stdio.h>

#define STATE_LINE_HEAD "retrace\tframe\tnow\tms\tgRandom\trand\tlevel\tx\ty\tz"

inline void StateLine__Write(FILE* out)
{
    fprintf(out, "%lld\t%d\t%u\t%u\t%08X\t%08X\t%d", gRetraces, gTime.frame, gTime.now, gTime.ms, gRandom.seed, gRandNext, gGame ? (int)gGame->setup.level : -1);
    if (gWorld && gWorld->players[0]) {
        const Vec3f& p = gWorld->players[0]->CActor::pos;
        fprintf(out, "\t%.9g\t%.9g\t%.9g\n", p.x, p.y, p.z);
    } else fprintf(out, "\t-\t-\t-\n");
}
