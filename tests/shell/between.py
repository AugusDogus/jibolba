#!/usr/bin/env python3
"""between.py [PLACE...]: the pictures in between (src/sdk/gx_between.h), headless.

Each place is played twice by picture_run, with and without them. The game has to take the same course, its own pictures have to be the same in every byte, and what is
drawn in between has to lie halfway: as far from the picture before as from the one behind, and with few pixels that neither of the two has nearby.
"mouse" turns the view by a tape with a mouse, slowly, quickly and in jerks: that is no jump of the camera, so none may be missing.
Environment: BUILD (default build/native/opt), TAK2_ISO, REF, JOBS as in tools/check; OUT (default build/pictures/between): pictures of a bad place stay there,
red_*.png shows what neither neighbour has.
"""
import concurrent.futures
import glob
import os
import shutil
import statistics
import struct
import subprocess
import sys
import numpy as np
from numpy.lib.stride_tricks import sliding_window_view
from PIL import Image

# tape, last retrace, pictures, options. Slow and fast cameras, two players, water, a dream with its blur, the menus.
PLACES = {
    "menu": ("menu", 2410, "1500-1508,2404-2406", []),
    "ST1D1": ("ST1D1", 1920, "1908-1916", ["--goto", "ST1D1", "1000"]),
    "ST1RR1": ("ST1D1", 1910, "1900-1908", ["--goto", "ST1RR1", "1000"]),
    "ST2RAA": ("ST1D1", 2310, "2300-2308", ["--goto", "ST2RAA", "1000"]),
    "DRMFORT": ("ST1D1", 2310, "2300-2308", ["--goto", "DRMFORT", "1000"]),
    "D_KrashKourse": ("ST1D1", 1910, "1900-1908", ["--goto", "D_KrashKourse", "1000"]),
    "d_Vine": ("ST1D1", 1910, "1900-1908", ["--goto", "d_Vine", "1000"]),
}
# Where a body bends while the camera hardly moves: the place, and x, y, x, y of a part of the picture. The whole picture does not show it if bones are wrong.
BODIES = {"ST1D1": (280, 200, 420, 390)}
HALF = (0.45, 0.85)         # distance to a neighbour, as a share of the distance between the two
UNEVEN = 0.12               # by how much the two distances may differ
STRANGE = 1.0               # % of the pixels, in the median of a place

BUILD = os.environ.get("BUILD", "build/native/opt")
ISO = os.environ.get("TAK2_ISO", "orig/G2FE78/game.iso")
REF = os.environ.get("REF", os.path.expanduser("~/.cache/jibolba/reference"))
OUT = os.environ.get("OUT", "build/pictures/between")


def picture(name):
    return np.asarray(Image.open(name)).astype(int)


def around(p, function):
    return function(sliding_window_view(np.pad(p, ((3, 3), (3, 3), (0, 0)), mode="edge"), (7, 7), axis=(0, 1)), axis=(-1, -2))


def play(name, folder, more):
    tape, last, shots, options = PLACES[name]
    os.makedirs(folder + "/cache")
    with open(folder + "/log", "w") as log:
        code = subprocess.run([BUILD + "/picture_run", ISO, f"{REF}/tapes/{tape}.t2rec", str(last), folder, "--shots", shots, "--size", "640", "480", "--cache", folder + "/cache"]
                              + options + more, stdout=log, stderr=log).returncode
    return "" if code == 0 else f"picture_run ended with {code}, see {folder}/log"


def check(name):
    plain, sixty = f"{OUT}/{name}/30", f"{OUT}/{name}/60"
    shutil.rmtree(f"{OUT}/{name}", ignore_errors=True)
    error = play(name, plain, []) or play(name, sixty, ["--60"])
    if error:
        return error
    if open(plain + "/state.tsv").read() != open(sixty + "/state.tsv").read():
        return "the game takes another course"
    own = sorted(glob.glob(plain + "/f?????.ppm"))
    for p in own:
        if open(p, "rb").read() != open(sixty + p[len(plain):], "rb").read():
            return f"another picture of the game: {p}"
    before, behind, strange, body = [], [], [], []
    for p, q in zip(own, own[1:]):
        middle = sixty + q[len(plain):-4] + "b.ppm"
        if int(q[-9:-4]) - int(p[-9:-4]) != 2:
            continue
        if not os.path.exists(middle):
            return f"nothing in between before {q}"
        a, b, c = picture(p), picture(middle), picture(q)
        way = abs(a - c).mean()
        before.append(abs(b - a).mean() / way)
        behind.append(abs(b - c).mean() / way)
        if name in BODIES:
            left, top, right, bottom = BODIES[name]
            x, y, z = (p[top:bottom, left:right] for p in (a, b, c))
            body.append((abs(y - x).mean() - abs(y - z).mean()) / abs(x - z).mean())
        red = ((b < np.minimum(around(a, np.min), around(c, np.min)) - 16) | (b > np.maximum(around(a, np.max), around(c, np.max)) + 16)).any(2)
        strange.append(100 * red.mean())
        shown = (b // 2).astype(np.uint8)
        shown[red] = (255, 0, 0)
        Image.fromarray(shown).save(f"{sixty}/red_{q[-9:-4]}.png")
    if not before:
        return "no pictures"
    x, y, z = statistics.median(before), statistics.median(behind), statistics.median(strange)
    text = f"{len(before)} in between, {x:.2f} from the one before, {y:.2f} from the one behind, {z:.2f} % strange pixels"
    if not (HALF[0] <= x <= HALF[1] and HALF[0] <= y <= HALF[1] and abs(x - y) <= UNEVEN and z <= STRANGE):
        return "not halfway: " + text
    if body and abs(statistics.median(body)) > UNEVEN:
        return f"a body has the pose of one of the neighbours, not one in between: uneven by {statistics.median(body):.2f}"
    shutil.rmtree(f"{OUT}/{name}")
    print(f"good {name}: {text}", flush=True)
    return ""


def check_mouse():
    """Tak stands in ST1D1 at retrace 900. Each movement: retraces, degrees to the right and up in all of them."""
    folder, records, now = f"{OUT}/mouse", [], 900
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder + "/cache")
    moves = [(30, 0, 0), (60, 60, 0), (10, 0, 0), (10, 90, 10), (10, 0, 0), (10, -120, -10), (10, 0, 0)] + [(2, 45, 0), (6, 0, 0), (2, -70, 0), (6, 0, 0)] * 5
    for count, right, up in moves:
        for _ in range(count):
            turn = struct.pack("<hh", *(round(v / count * 65536 / 360) for v in (right, up)))
            records.append(struct.pack("<I", now) + bytes(12) + struct.pack(">10xbx", -1) * 3 + turn + bytes(12))
            now += 1
    with open(folder + "/tape.t2rec", "wb") as f:
        f.write(b"T2REC4\n" + struct.pack("<I", len(records)) + b"".join(records))
    with open(folder + "/log", "w") as log:
        code = subprocess.run([BUILD + "/picture_run", ISO, folder + "/tape.t2rec", str(now), folder, "--level", "ST1D1", "--shots", f"920-{now - 4}", "--size", "64", "48", "--60",
                               "--cache", folder + "/cache"], stdout=log, stderr=log).returncode
    if code:
        return f"picture_run ended with {code}, see {folder}/log"
    own = glob.glob(folder + "/f?????.ppm")
    missing = sum(not os.path.exists(p[:-4] + "b.ppm") for p in own)
    if missing or not own:
        return f"{missing} of {len(own)} pictures have none in between while the mouse turns the view"
    shutil.rmtree(folder)
    print(f"good mouse: {len(own)} in between, none is missing", flush=True)
    return ""


def main():
    names = sys.argv[1:] or [*PLACES, "mouse"]
    bad = 0
    with concurrent.futures.ThreadPoolExecutor(max(1, int(os.environ.get("JOBS", "6")) // 2)) as pool:
        for name, error in zip(names, pool.map(lambda name: check_mouse() if name == "mouse" else check(name), names)):
            if error:
                bad += 1
                print(f"BAD  {name}: {error}", flush=True)
    print(f"pictures in between: {len(names) - bad} of {len(names)} places good")
    return bad != 0


sys.exit(main())
