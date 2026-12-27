#!/usr/bin/env python3
"""press.py OUT LAST RETRACE:BUTTON[+HOLD]...: writes a tape (src/sdk/input_tape.h) with these presses, each 4 retraces long or HOLD.
Buttons: A B X Y Z L R START UP DOWN LEFT RIGHT."""
import struct, sys
BITS = dict(LEFT=1, RIGHT=2, DOWN=4, UP=8, Z=0x10, R=0x20, L=0x40, A=0x100, B=0x200, X=0x400, Y=0x800, START=0x1000)
out, last, presses = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
held = {}
for press in presses:
    at, button = press.split(':')
    button, _, hold = button.partition('+')
    for r in range(int(at), int(at) + int(hold or 4)):
        held[r] = held.get(r, 0) | BITS[button]
with open(out, 'wb') as f:
    f.write(b'T2REC2\n' + struct.pack('<I', last))
    for r in range(last):
        f.write(struct.pack('<I', r + 1) + struct.pack('>H', held.get(r + 1, 0)) + bytes(10) + bytes(2))
