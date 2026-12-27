#!/usr/bin/env python3
"""make_tape.py TAPE LAST_RETRACE PRESS...: writes an input tape (src/sdk/input_tape.h). PRESS is RETRACE:BUTTON:HOW_LONG in the words of reference/tapes.txt, or
random:SEED:FROM:TO for the stick and the four face buttons by chance between two retraces."""
import random, struct, sys
MASK = dict(LEFT=1, RIGHT=2, DOWN=4, UP=8, Z=0x10, R=0x20, L=0x40, A=0x100, B=0x200, X=0x400, Y=0x800, START=0x1000)
last = int(sys.argv[2]); pads = [[0, 0, 0] for _ in range(last + 1)]
for press in sys.argv[3:]:
    a, b, c, *d = press.split(':')
    if a == 'random':
        chance = random.Random(int(b))
        for i in range(int(c), min(int(d[0]), last + 1)):
            if i % 15 == int(c) % 15: now = [chance.choice((0, 0, 0x100, 0x200, 0x400, 0x800)), chance.randint(-100, 100), chance.randint(-100, 100)]
            pads[i] = list(now)
        continue
    for i in range(int(a), min(int(a) + int(c), last + 1)): pads[i][0] |= MASK[b]
with open(sys.argv[1], 'wb') as f:
    f.write(b'T2REC2\n' + struct.pack('<I', last + 1))
    for i, (b, x, y) in enumerate(pads): f.write(struct.pack('<I', i) + struct.pack('>Hbb', b, x, y) + bytes(10))
