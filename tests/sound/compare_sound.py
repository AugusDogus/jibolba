#!/usr/bin/env python3
"""compare_sound.py PORT.wav REFERENCE.wav EQUAL OTHER: the whole sound of a run against the reference, tick by tick. EQUAL is how many ticks have to be the
same to the last bit from the start on, OTHER how many behind them may differ (tests/sound/known.txt). Exit code 0: it is that good or better."""
import sys
import numpy as np


def read(path):
    data = np.fromfile(path, '<i2', offset=44)
    return data[:len(data) // 320 * 320].reshape(-1, 320).astype(np.int32)


port, reference = map(read, sys.argv[1:3])
equal, other = map(int, sys.argv[3:5])
missing = len(reference) - len(port)    # the reference plays on to the end of the tape's last retrace and the next one
n = min(len(port), len(reference))
off = np.abs(port[:n] - reference[:n]).max(axis=1)
bad = np.flatnonzero(off)
first = int(bad[0]) if len(bad) else n
print(f'{n} ticks, the first {first} equal, {len(bad)} differ, by {off.max()} at most')
if not 0 <= missing <= 8:
    print(f'the port has {len(port)} ticks, the reference {len(reference)}')
sys.exit(first < min(equal, n) or len(bad) > other or not 0 <= missing <= 8 or not port.any())
