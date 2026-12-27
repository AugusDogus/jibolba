#!/usr/bin/env python3
"""compare_pictures.py REFERENCE DIR: compares DIR/s*.ppm (play_pictures) with REFERENCE/s*.png of the same number.
Exit code 0: in every picture the mean colours of 8 x 6 cells are within 2 of 255, and at most 3 % of the pixels differ by 16 or more (edges)."""
import glob
import os
import sys

import numpy as np
from PIL import Image


def load(path):
    return np.asarray(Image.open(path).convert("RGB")).astype(int)


def cells(a):
    h, w = a.shape[0] // 6, a.shape[1] // 8
    return a[: h * 6, : w * 8].reshape(6, h, 8, w, 3).mean((1, 3))


def main():
    reference, drawn = sys.argv[1:3]
    paths, bad = sorted(glob.glob(os.path.join(drawn, "s*.ppm"))), 0
    for path in paths:
        name = os.path.basename(path)[:-4]
        a, b = load(os.path.join(reference, name + ".png")), load(path)
        if a.shape != b.shape:
            print(f"{name}: BAD, sizes {a.shape[1]}x{a.shape[0]} and {b.shape[1]}x{b.shape[0]}")
            bad += 1
            continue
        d = abs(a - b).max(2)
        mean, far = abs(cells(a) - cells(b)).max(), (d >= 16).mean() * 100
        good = mean <= 2 and far <= 3
        bad += not good
        print(f"{name}: {'good' if good else 'BAD'}, cell means within {mean:.2f}; pixels that differ {(d > 0).mean() * 100:.2f} %, by 3 or more {(d >= 3).mean() * 100:.2f} %, by 16 or more {far:.2f} %")
    if not paths:
        print(f"no pictures in {drawn}")
    return bad > 0 or not paths


if __name__ == "__main__":
    sys.exit(main())
