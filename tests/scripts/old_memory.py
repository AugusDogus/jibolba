#!/usr/bin/env python3
"""old_memory.py IMAGE: the enemies that do not begin while a level loads in the reference, for --old-memory of the programs with the logged units.
IMAGE is the reference's memory at the end of loading (--ref-dumps loaded:LEVEL).

CEnemy::Setup reads an enemy's state and phase before anything has set them (enemy_hits.cpp, CEnemy__SetState). The port gives them 0, and the enemy begins at
once. On the console they are what the memory held before, which depends on the way into the level. With another number most enemies begin at once as well; but
with state 0 and another phase an enemy first gets phase 0 and begins one step later, so it draws its random numbers later."""
import os
import re
import sys

import numpy as np

ROOT = os.path.join(os.path.dirname(os.path.realpath(__file__)), "../..")
SERIAL, KIND, STATE, PHASE, BEFORE = 0x110, 0x824, 0x928, 0x934, 0x93C      # on the console (enemy_class.h, actor_base.h)
VTABLE, SIZE, PUFFER = 0x30, 0x940, 6


def old_memory(image):
    """N,N=P,...: their CActor::serial, and P if the phase was still the old one. All of them are in state 0. In phase 0, which has a phase before it only if
    that was old; or in another phase, but for a puffer: it waits in phase 5 of state 0 after it has begun."""
    vtable = int(re.search(r"^CEnemy__vtable = \S+:0x(\w+);", open(ROOT + "/config/G2FE78/symbols.txt").read(), re.M)[1], 16)
    words = np.fromfile(image, dtype=">u4")
    objects = np.nonzero(words == vtable)[0] - VTABLE // 4
    objects = objects[(objects >= 0) & (objects + SIZE // 4 < len(words))]
    serial, kind, state, phase, before = (words[objects + offset // 4] for offset in (SERIAL, KIND, STATE, PHASE, BEFORE))
    old = (state == 0) & np.where(phase == 0, before != 0, kind != PUFFER)
    return ",".join(f"{n}={int(p)}" if p else str(n) for n, p in sorted(zip(serial[old], phase[old].astype(np.int32))))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    print(old_memory(sys.argv[1]))
