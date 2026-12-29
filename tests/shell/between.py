#!/usr/bin/env python3
"""between.py [PLACE...]: the pictures in between (src/sdk/gx_between.h), headless.

Each place is played twice by picture_run, with and without them. The game has to take the same course, its own pictures have to be the same in every byte, and what is
drawn in between has to lie halfway: as far from the picture before as from the one behind, and with few pixels that neither of the two has nearby.
"mouse" turns the view by a tape with a mouse, slowly, quickly and in jerks: that is no jump of the camera, so none may be missing.
"ring", "list" and "pause" open and close the windows of both main menus and of the pause menu, which spin, grow and shrink: a window has to go halfway as a whole, with
every letter and every piece of its frame, and what jumps on it, as the mark of the selected entry or another text, may not be seen on the way.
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

# The first bytes of the tape (src/sdk/input_tape.h), options, last retrace, the retraces from which on the windows are looked at, and presses.
START, DOWN, UP, RIGHT, A, B = 0x1000, 4, 8, 2, 0x100, 0x200
TITLE = [(523, DOWN), (565, A), (879, START)]
WINDOWS = {
    "ring": (b"T2REC7", [], 2400, 1050, TITLE + [(1053, DOWN), (1127, A), (1232, DOWN), (1276, B),       # Options
                                                 (1450, RIGHT), (1524, A), (1840, B),                     # Load Game
                                                 (2014, DOWN), (2027, RIGHT), (2101, A), (2216, DOWN), (2260, B)]),       # Extras
    "list": (b"T2REC8", [], 2450, 1050, TITLE + [(1053, DOWN), (1065, DOWN), (1077, DOWN), (1089, DOWN), (1163, A), (1268, DOWN), (1312, B),
                                                 (1486, DOWN), (1560, A), (1876, B),
                                                 (2050, DOWN), (2062, DOWN), (2074, DOWN), (2148, A), (2264, DOWN), (2308, B)]),
    "pause": (b"T2REC6", ["--level", "ST1D1"], 2700, 990, [(1000, START), (1060, DOWN), (1080, DOWN), (1100, DOWN), (1130, A), (1230, B),      # Options
                                                           (1330, DOWN), (1360, A), (1460, B),            # Controls
                                                           (1560, DOWN), (1590, A), (1690, B),            # "Main Menu?"
                                                           (1800, UP), (1820, UP), (1840, UP), (1860, UP), (1900, A), (2100, B),          # Save Game
                                                           (2300, DOWN), (2340, A), (2460, RIGHT), (2500, RIGHT)]),       # Juju Potions, and two other cards
}
SCREEN = np.array([640, 480])
WINDOW = 12                 # quads at least that a window has
LEAST_SPINS = 60            # pictures in which a window moved, in each of the three
FAR = 0.06 * 640            # what goes farther than this in one picture and stood still before has jumped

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


def read_quads(name):
    """For each picture its windows, for each of these its quads, for each of these its corners in the picture of the game and in the one before that."""
    pictures = {}
    with open(name) as f:
        for line in f:
            retrace, quad, window, *corners = line.split("\t")
            if window not in ("(nil)", "0"):
                pictures.setdefault(int(retrace), {}).setdefault(window, {})[int(quad)] = np.array(corners, float).reshape(2, 4, 2) * SCREEN
    return pictures


def fit(a, b):
    """The affine map that takes the points a to b as well as one can."""
    return np.linalg.lstsq(np.c_[a.reshape(-1, 2), np.ones(a.size // 2)], b.reshape(-1, 2), rcond=None)[0]


def off(m, a, b):
    return abs(a @ m[:2] + m[2] - b).max((1, 2))


def common(a, b):
    """Which quads share a movement, the one that most of them have."""
    count, best = len(a), np.zeros(len(a), bool)
    largest = np.argsort(-abs(a[:, 2] - a[:, 0]).prod(1))[:4]
    for i in [*largest, *range(0, count, max(1, count // 12))]:
        for j in range(i + 1, count, max(1, count // 3)):
            same = off(fit(a[[i, j]], b[[i, j]]), a, b) < 1
            if same.sum() > best.sum():
                best = same
    return best


def look_at_windows(pictures):
    """How many times a window moved, how often it did not go halfway, how many quads jumped, and what is wrong."""
    moved, stayed, jumped, wrong, before, rested = 0, 0, 0, [], {}, set()
    for retrace, windows in pictures.items():
        rests = set()
        for window, quads in windows.items():
            ids = np.array([i for i in quads if i in before.get(window, ())])
            if not len(ids):
                continue
            a = np.array([before[window][i][0] for i in ids])
            b, half = (np.array([quads[i][k] for i in ids]) for k in (0, 1))
            # How far it is from the middle of both places: nowhere, or on an arc, and as a whole
            aside = half - (a + b) / 2
            step = abs(b - a).max((1, 2))
            jumps = np.array([far > FAR and i in rested for i, far in zip(ids, step)])
            lost = jumps & (abs(half - b).max((1, 2)) > 2)      # not at its new place, but that may be on a window that moves
            rests |= set(ids[step < 1])
            every, new, between = ids, b, half
            # While one window closes, the next one on the same screen can already open
            while len(ids) >= WINDOW:
                same = common(a, b)
                if same.sum() < WINDOW or same.mean() < 0.4:        # things that each go their own way
                    break
                if off(fit(b[same], aside[same]), b, aside)[same].max() > 1:
                    wrong.append(f"retrace {retrace}: a window is torn, of {len(ids)} quads")
                way = abs(b - a)[same].max()
                if way > 2:
                    moved += 1
                    stayed += abs(aside[same]).max() > 0.2 * way + 1
                lost &= off(fit(b[same], half[same]), new, between) > 2
                ids, a, b, half, aside = (x[~same] for x in (ids, a, b, half, aside))
            jumped += jumps.sum()
            wrong += [f"retrace {retrace}: quad {i} has jumped and is seen on the way" for i in every[lost]]
        before, rested = windows, rests
    return moved, stayed, jumped, wrong


def check_windows(name):
    head, options, last, first, presses = WINDOWS[name]
    folder = f"{OUT}/{name}"
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder + "/cache")
    records = [struct.pack("<I", at + i) + struct.pack(">H", button) + bytes(10) + struct.pack(">10xbx", -1) * 3 + bytes(24) for at, button in presses for i in range(4)]
    with open(folder + "/tape.t2rec", "wb") as f:
        f.write(head + b"\n" + struct.pack("<I", len(records)) + b"".join(records))
    with open(folder + "/log", "w") as log:
        code = subprocess.run([BUILD + "/picture_run", ISO, folder + "/tape.t2rec", str(last), folder, "--size", "64", "48", "--60", "--quads", f"{first}-{last}", "--host-words",
                               "--card", folder + "/card.raw", "--cache", folder + "/cache"] + options, stdout=log, stderr=log).returncode
    if code:
        return f"picture_run ended with {code}, see {folder}/log"
    moved, stayed, jumped, wrong = look_at_windows(read_quads(folder + "/quads.tsv"))
    if wrong:
        return f"{len(wrong)} faults in the windows, {wrong[0]}"
    if moved < LEAST_SPINS or stayed > moved // 10 or not jumped:
        return f"a window moved in {moved} pictures and did not go halfway in {stayed}, and {jumped} quads jumped, see {folder}"
    shutil.rmtree(folder)
    print(f"good {name}: a window moved in {moved} pictures and is whole in each one in between, {moved - stayed} times halfway; none of {jumped} quads that jumped is on the way", flush=True)
    return ""


def run(name):
    return check_mouse() if name == "mouse" else check_windows(name) if name in WINDOWS else check(name)


def main():
    names = sys.argv[1:] or [*PLACES, "mouse", *WINDOWS]
    bad = 0
    with concurrent.futures.ThreadPoolExecutor(max(1, int(os.environ.get("JOBS", "6")) // 2)) as pool:
        for name, error in zip(names, pool.map(run, names)):
            if error:
                bad += 1
                print(f"BAD  {name}: {error}", flush=True)
    print(f"pictures in between: {len(names) - bad} of {len(names)} places good")
    return bad != 0


sys.exit(main())
