#!/usr/bin/env python3
"""compare_music.py PORT.wav BOTH.wav VOICES.wav [RETRACES]: the music of the port against the reference. BOTH is what the reference plays, VOICES the same run
without music, and the port has music only. Exit code 0: PORT added to VOICES is BOTH in every sample, up to this retrace if there is one."""
import sys
import numpy as np

TICKS = 16.6833 / 5     # in a retrace


def read(path):
    data = np.fromfile(path, '<i2', offset=44)
    return data[:len(data) // 320 * 320].reshape(-1, 160, 2).astype(np.int32)


port, both, voices = map(read, sys.argv[1:4])
missing = len(both) - len(port)         # the reference plays on to the end of the tape's last retrace and the next one
n = min(len(port), len(both), len(voices))
if len(sys.argv) > 4:
    n = min(n, int(int(sys.argv[4]) * TICKS))
off = np.abs(np.clip(port[:n] + voices[:n], -32768, 32767) - both[:n]).max(axis=(1, 2))
music = np.any(both[:n] != voices[:n], axis=(1, 2)).sum()
bad = np.flatnonzero(off)
print(f'{n} ticks, {music} with music, {len(bad)} differ' + (f', the first in retrace {bad[0] / TICKS:.0f}, the largest difference is {off.max()} in {off.argmax() / TICKS:.0f}' if len(bad) else ''))
if not 0 <= missing <= 8:
    print(f'the port has {len(port)} ticks, the reference {len(both)}')
sys.exit(len(bad) > 0 or not 0 <= missing <= 8 or not music)
