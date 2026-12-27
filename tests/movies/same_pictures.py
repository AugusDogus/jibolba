#!/usr/bin/env python3
"""same_pictures.py ONE OTHER SHEET.png: are the pictures fNNNNN.ppm of picture_run in the two folders the same? They may be from two graphics cards: the mean
colours of 8 x 6 cells within 1 of 255, and at most 0.5 % of the pixels off by more than 8. SHEET has them side by side. Exit code 0: all are, and some are not black."""
import glob
import os
import sys

import numpy as np
from PIL import Image

one, other, sheet = sys.argv[1:]
names = sorted({os.path.basename(p) for folder in (one, other) for p in glob.glob(folder + "/f*.ppm")})
bad, bright, rows = 0, 0, []
for name in names:
    if not all(os.path.exists(f"{folder}/{name}") for folder in (one, other)):
        print("BAD ", name, "is only in one of the folders")
        bad += 1
        continue
    a, b = (np.asarray(Image.open(f"{folder}/{name}").convert("RGB")).astype(int) for folder in (one, other))
    cells = abs((a - b).reshape(6, a.shape[0] // 6, 8, a.shape[1] // 8, 3).mean((1, 3))).max()
    pixels = (abs(a - b).max(2) > 8).mean() * 100
    good = cells <= 1 and pixels <= 0.5
    print("good" if good else "BAD ", name, f"cells within {cells:.2f}, {pixels:.2f} % of the pixels off, mean colour {b.mean():.0f}")
    bad += not good
    bright += b.mean() > 8
    rows.append(np.concatenate([a, b], 1))
if rows:
    Image.fromarray(np.concatenate(rows).astype(np.uint8)).save(sheet)
print(f"{len(names) - bad} of {len(names)} pictures are the same")
sys.exit(1 if bad or bright < 3 else 0)
