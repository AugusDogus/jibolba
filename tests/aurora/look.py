#!/usr/bin/env python3
"""look.py [LEVEL...]: the Look (src/sdk/gx_main.h) in the levels of PLACES and HIDDEN. Exit code 0: all good.

  - it changes nothing in the course of the game
  - it can be switched on and off in a run: the pictures behind the change have the same bytes as those of a run that had this Look from the start
  - the pictures in between two of the game have it too, and leave the game's own as they are
  - each part of it changes the picture, but not the black bars and not much: that is where a broken pass shows
  - the occlusion does not show through fog and glows: where the original is even, it is as bright with it
  - every shader that lights could be made to light by the pixel
  - each vertex array is copied once a picture (src/sdk/gx_arrays.cpp)
Whether it is beautiful has to be seen: build/pictures/look/LEVEL.png has the pictures side by side.
Environment: TAK2_ISO, REF, BUILD as in places.py, JOBS (default 3). Needs picture_run and a graphics card, no window."""
import concurrent.futures
import os
import re
import shutil
import subprocess
import sys

import numpy as np
from PIL import Image

from places import BUILD, ISO, REF, ROOT

OUT = ROOT + "/build/pictures/look"
JOBS = int(os.environ.get("JOBS", "3"))       # with several samples each needs about 300 MB on the graphics card
SHOT, CHANGE = 2700, 1900
# name: the Look, another Look from CHANGE on, how far the mean of all colours may lie from that of the original (least, most)
RUNS = {
    "original": ("original", None, 0, 0),
    "light": ("original,light", None, 0.001, 3),
    "highlights": ("original,light,highlights", None, 0.001, 4),
    "anisotropy": ("original,anisotropy", None, 0.0005, 3),
    "occlusion": ("original,occlusion=0.6", None, 0.1, 8),
    "bloom": ("original,bloom=1", None, 0.05, 12),
    "sharpening": ("original,sharpening=0.3", None, 0.05, 4),
    "vivid": ("original,vivid=1", None, 0.5, 15),
    "warm": ("original,warm=1", None, 0.5, 15),
    "msaa": ("original,msaa=4", None, 0.05, 4),
    "full": ("full,msaa=1", None, 0.5, 12),
    "full msaa": ("full", None, 0.5, 12),
    "60 original": ("original", None, 0, 0),
    "60 pictures": ("full,msaa=1", None, 0.5, 12),
    "switched on": ("original", "full", 0.5, 12),
    "switched off": ("full,msaa=1", "original", 0, 0),
}
# D_KrashKourse has two players, one above the other. ST2RAB is the only level seen so far with textures that have smaller copies, so that anisotropy does something;
# ST2RAA is bright enough for bloom.
PLACES = {
    "ST2RAA": [name for name in RUNS if name != "anisotropy"],
    "ST2RAB": ["original", "anisotropy", "full", "switched on", "switched off"],
    "D_KrashKourse": ["original", "light", "occlusion", "full", "full msaa", "60 original", "60 pictures", "switched on", "switched off"],
}
# Far mountains that are nothing but fog, and a white glow of particles in front of a corner: the retrace of the picture.
HIDDEN = {"PLNTRM1A": 2700, "ST2MJINT": 2800}
EVEN = 8                # pixels of the edge of a square in which the original has one colour
SAME = {"60 original": "original", "60 pictures": "full", "switched on": "full", "switched off": "original"}


def play(level, name, shot=SHOT):
    look, later = RUNS[name][:2]
    out = f"{OUT}/{level}/{name.replace(' ', '_')}"
    cache = f"{ROOT}/build/pictures/cache/look_{level}_{name.replace(' ', '_')}"
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    os.makedirs(cache, exist_ok=True)
    command = [BUILD + "/picture_run", ISO, REF + "/tapes/ST1D1.t2rec", str(shot + 10), out, "--goto", level, "1500", "--shots", str(shot), "--size", "960", "720", "--cache", cache, "--look", look]
    if name.startswith("60 "):
        command.append("--60")
    if later:
        command += ["--change-look", str(CHANGE), later]
    env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")}
    with open(out + "/log", "w") as log:
        code = subprocess.run(command, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=900).returncode
    text = open(out + "/log").read()
    counts = re.search(r"by the pixel (\d+), that could not be made so (\d+)", text)
    if code or not counts:
        return f"exit code {code}, see {out}/log"
    if int(counts[1]) == 0 or int(counts[2]):
        return f"{counts[1]} shaders light by the pixel, {counts[2]} could not be made so"
    arrays = max(int(n) for n in re.findall(r"arrays (\d+)", text))
    return f"{arrays} bytes of vertex arrays in one picture: they are copied more than once" if arrays > 6 << 20 else None


def check(level, faults):
    first = open(f"{OUT}/{level}/original/state.tsv").read()
    pictures = {}
    for name in PLACES[level]:
        least, most = RUNS[name][2:]
        out = f"{OUT}/{level}/{name.replace(' ', '_')}"
        if faults[name]:
            print("BAD ", level, name, faults[name])
            continue
        p = pictures[name] = np.asarray(Image.open(f"{out}/f{SHOT:05d}.ppm")).astype(int)
        off = abs(p - pictures["original"]).mean()
        why = []
        if open(out + "/state.tsv").read() != first:
            why.append("the game takes another course")
        if not least <= off <= most:
            why.append(f"the colours are off by {off:.4f}, not {least} to {most}")
        if name in SAME and (p != pictures[SAME[name]]).any():
            why.append(f"not the picture of \"{SAME[name]}\"")
        if name == "60 pictures" and "60 original" in pictures:     # the Look changes the picture in between as much as the game's own
            between, plain = (np.asarray(Image.open(f"{OUT}/{level}/{n}/f{SHOT:05d}b.ppm")).astype(int) for n in ("60_pictures", "60_original"))
            changed = abs(between - plain).mean()
            if not 0.8 * off <= changed <= 1.25 * off:
                why.append(f"the Look changes the picture in between by {changed:.2f}, the game's own by {off:.2f}")
        faults[name] = "; ".join(why)
        print("BAD " if why else "good", level, name, faults[name] or f"off by {off:.4f}")
    if pictures:
        Image.fromarray(np.concatenate(list(pictures.values()), 1).astype(np.uint8)).save(f"{OUT}/{level}.png")
    return not any(faults.values())


def check_hidden(level, faults):
    if any(faults.values()):
        print("BAD ", level, "; ".join(f for f in faults.values() if f))
        return False
    original, occlusion = (np.asarray(Image.open(f"{OUT}/{level}/{name}/f{HIDDEN[level]:05d}.ppm")).astype(int) for name in ("original", "occlusion"))
    Image.fromarray(np.concatenate([original, occlusion], 1).astype(np.uint8)).save(f"{OUT}/{level}.png")

    def squares(p):
        return p.reshape(p.shape[0] // EVEN, EVEN, p.shape[1] // EVEN, EVEN, 3)
    of = squares(original)
    even = ((of.max((1, 3)) - of.min((1, 3))).max(2) <= 2) & (of.mean((1, 3, 4)) > 30)
    darker = squares(original - occlusion).max((1, 3, 4))[even]
    bad = (darker > 8).mean() * 100 if even.any() else 100
    good = bad <= 1 and (original != occlusion).any()
    print("good" if good else "BAD ", level, f"{even.mean() * 100:.0f} % of the picture is even, {bad:.2f} % of that is darker with the occlusion")
    return good


def main():
    levels = sys.argv[1:] or [*PLACES, *HIDDEN]
    if any(level not in PLACES and level not in HIDDEN for level in levels):
        sys.exit("look.py: only these levels: " + " ".join([*PLACES, *HIDDEN]))
    with concurrent.futures.ThreadPoolExecutor(JOBS) as pool:
        runs = {(level, name): pool.submit(play, level, name) for level in levels if level in PLACES for name in PLACES[level]}
        runs.update({(level, name): pool.submit(play, level, name, HIDDEN[level]) for level in levels if level in HIDDEN for name in ("original", "occlusion")})
        faults = {level: {name: run.result() for (of, name), run in runs.items() if of == level} for level in levels}
    good = [(check if level in PLACES else check_hidden)(level, faults[level]) for level in levels]
    return 0 if all(good) else 1


if __name__ == "__main__":
    sys.exit(main())
