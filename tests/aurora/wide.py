#!/usr/bin/env python3
"""wide.py [LEVEL...]: the game in a wide picture against the same run at 4:3. Exit code 0: all good.

The width of the picture must not change the course of the game, although the game asks what was drawn: particles live while they are seen, bones move while their
actor is seen. So the state (places, random numbers, clock) has to be the same in every retrace. The pictures are compared too: the middle of the wide one is the
4:3 one, there is something at its sides, nothing ends where the 4:3 picture does, and flask, score and time are at the edges of the wide one. Needs a graphics card, the disc image and the tapes
of the reference; the target is place_run.
Environment: TAK2_ISO, REF, BUILD (default build/native/opt), JOBS (default 6). Output: build/pictures/wide."""
import concurrent.futures
import os
import shutil
import subprocess
import sys

import numpy as np

from places import BUILD, ISO, JOBS, REF, ROOT, load

OUT = ROOT + "/build/pictures/wide"
LAST = 2900
# Level, shape and pictures. Each has parted once when something was made for the picture alone: ST1RR2 by drops at the sides that make waves, d_Arena by the
# animation of a fighter at the edge. There the picture at 1650 has the controller over the darkened level. In DRMFORT a
# shadow was wrong at 854 columns only. "menu" is no level but the tape of that name: the main menu, Extras and Options. What lies over the whole picture is drawn wider, so ST1N2 has no middle.
# The rectangles are places of the display in the 4:3 picture: the edge it belongs to, then left, top, right and bottom.
FLASK, OTHER_FLASK = ("left", 20, 20, 130, 180), ("right", 520, 20, 640, 180)
RUNS = [
    ("menu", "21:9", "1400,1500,1680,2080"),
    ("ST1D1", "21:9", "1750,2150,2700"),
    ("ST1RR2", "21:9", "1750,2330,2700"),
    ("d_Arena", "21:9", "1650,1750,2330,2700", FLASK, ("left", 20, 20, 190, 60), ("right", 460, 20, 640, 60)),
    ("d_Tennis", "16:9", "1650,2330,2700", FLASK, OTHER_FLASK),
    ("d_Vine", "21:9", ""),
    ("DRMFORT", "16:9", "1750,2150,2330"),
    ("ANMLPZZL", "16:9", "1750,2700", FLASK),
    ("ST1N2", "16:9", ""),
]
PIXELS = 0.3        # percent of the middle that may differ by more than 8 of 255
SEAM = 2            # of 255: a step in the mean brightness from one column to the next at an edge of the 4:3 picture, if there is none like it close by


def seam(picture, column):
    """Whether something ends at this column in most of the lines, as a panel does that covers only the 4:3 picture."""
    steps = abs(np.diff(picture[:, column - 21:column + 21].mean(2), axis=1).mean(0))     # steps[20]: from column - 1 to column
    return steps[19:22].max() > max(SEAM, 3 * np.r_[steps[:18], steps[23:]].max())


def display(narrow, wide, box):
    """Of a place of the display: how many pixels it has there in the 4:3 picture, and whether it is at the edge of the wide one. What the 4:3 picture has there
    and the middle of the wide one has not is the display; it is partly transparent, so at the edge it is only alike."""
    edge, left, top, right, bottom = box
    more = wide.shape[1] - narrow.shape[1]
    here = narrow[top:bottom, left:right]
    middle = wide[top:bottom, left + more // 2:right + more // 2]
    outside = wide[top:bottom, left:right] if edge == "left" else wide[top:bottom, left + more:right + more]
    of_display = abs(here - middle).max(2) > 8
    count = int(of_display.sum())
    return count, count < 200 or abs(here - outside)[of_display].mean() < 0.7 * abs(here - middle)[of_display].mean()


def play(level, shape, shots):
    across, down = map(int, shape.split(":"))
    columns = 2 * int(240 * across / down + 0.5)
    out = f"{OUT}/{level}_{across}_{down}"
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    cache = f"{ROOT}/build/pictures/cache/wide_{level}_{across}"
    os.makedirs(cache, exist_ok=True)
    tape = ["menu.t2rec", str(LAST), out] if level == "menu" else ["ST1D1.t2rec", str(LAST), out, "--goto", level, "1500"]
    command = [BUILD + "/place_run", ISO, REF + "/tapes/" + tape[0], *tape[1:], "--size", str(columns), "480", "--aspect", shape, "--cache", cache]
    if shots:
        command += ["--shots", shots]
    env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")}
    with open(out + "/log", "w") as log:
        code = subprocess.run(command, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=600).returncode
    return out, code


def check(run):
    level, shape, shots, *boxes = run
    (narrow, a), (wide, b) = play(level, "4:3", shots), play(level, shape, shots)
    if a or b:
        return False, f"{level}: exit codes {a} and {b}, see {wide}/log"
    first = None
    with open(narrow + "/state.tsv") as x, open(wide + "/state.tsv") as y:
        for p, q in zip(x, y, strict=True):
            if p != q:
                first = p.split("\t")[0]
                break
    if first:
        return False, f"{level} {shape}: another run from retrace {first} on, see {OUT}"
    worst, seen = 0, [0] * len(boxes)
    for shot in filter(None, shots.split(",")):
        p, q = load(f"{narrow}/f{int(shot):05d}.ppm"), load(f"{wide}/f{int(shot):05d}.ppm")
        side = (q.shape[1] - p.shape[1]) // 2
        differs = abs(q[:, side:side + p.shape[1]] - p).max(2) > 8
        for i, box in enumerate(boxes):
            count, at_edge = display(p, q, box)
            seen[i] = max(seen[i], count)
            if not at_edge:
                return False, f"{level} {shape} at {shot}: the display of {box[1:]} at 4:3 is not at the {box[0]} edge, see {OUT}"
            differs[box[2]:box[4], box[1]:box[3]] = False
        off = differs.mean() * 100
        if off > PIXELS:
            return False, f"{level} {shape} at {shot}: {off:.2f} % of the middle are not as at 4:3, see {OUT}"
        if min(q[:, :side].std(), q[:, -side:].std()) < 2:
            return False, f"{level} {shape} at {shot}: nothing is drawn at one side, see {OUT}"
        if seam(q, side) or seam(q, side + p.shape[1]):
            return False, f"{level} {shape} at {shot}: something ends at the edge of the 4:3 picture, see {OUT}"
        worst = max(worst, off)
    for count, box in zip(seen, boxes):
        if count < 200:
            return False, f"{level} {shape}: the display of {box[1:]} is in the middle in every picture, as at 4:3, or was never shown, see {OUT}"
    return True, f"{level} {shape}: the same run" + (f", {worst:.2f} % of the middle off" if shots else "")


def main():
    runs = [run for run in RUNS if not sys.argv[1:] or run[0] in sys.argv[1:]]
    with concurrent.futures.ThreadPoolExecutor(max(1, JOBS // 2)) as pool:
        results = list(pool.map(check, runs))
    for good, text in results:
        print("good" if good else "BAD ", text, sep="  ")
    return 0 if runs and all(good for good, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())
