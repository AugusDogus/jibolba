#!/usr/bin/env python3
"""places.py [NAME...]: pictures of the game at the places of places.txt, compared with those of the reference. Exit code 0: all good.

A picture is found by its content, not by the number of its retrace: this run is searched for the stretch with the state (random numbers, Tak's place) that
the reference has at the retrace of places.txt. Of the pictures that the game ends in the few retraces from there on, the one most like the reference's counts.
When this was written both had the same state in the same retrace everywhere, and in 278 of 295 pictures fewer than 0.005 % of the
pixels differed by more than 8 of 255; the worst had 0.15 %, and a mean colour off by 0.53. So the limits can be small: the mean colours of 8 x 6 cells within 1
of 255, and at most 0.3 % of the pixels off by more than 8.

place_run draws them: picture_run with the logged units, because only those know all random numbers and which enemies do not begin (picture_run.cpp).
The pictures of the reference are made once, in a headless compositor, for all clones: 5 minutes. They belong to the game: keep them out of repositories.
Environment: TAK2_ISO, REF (the folder of the reference), REFERENCE_PICTURES (default ~/.cache/jibolba/pictures), BUILD (default build/native/opt; with build/native/windows-x86_64 it runs under Wine), JOBS (default 6),
CELLS (the limit for the mean colours; 1.5 for a graphics card of another maker, whose roundings add up where many particles lie over each other),
RUNNER (what starts the program, for instance an emulator), LIMIT (seconds for one run, default 300).
Output: build/pictures/places/result.tsv, NAME/log, and for what is not good NAME/bad_RETRACE.png: the reference, this run, the difference times 8."""
import concurrent.futures
import fcntl
import hashlib
import os
import re
import shutil
import subprocess
import sys

import numpy as np
from PIL import Image

import tapes

HERE = os.path.dirname(os.path.realpath(__file__))
ROOT = os.path.realpath(os.path.join(HERE, "../.."))
CACHE = os.path.expanduser("~/.cache/jibolba")
REF = os.path.realpath(os.environ.get("REF", CACHE + "/reference"))
STORE = os.environ.get("REFERENCE_PICTURES", CACHE + "/pictures")
BUILD = os.path.join(ROOT, os.environ.get("BUILD", "build/native/opt"))
ISO = os.environ.get("TAK2_ISO", ROOT + "/orig/G2FE78/game.iso")
OUT = ROOT + "/build/pictures/places"
JOBS = int(os.environ.get("JOBS", "6"))
RUNNER = os.environ.get("RUNNER", "").split()
LIMIT = int(os.environ.get("LIMIT", "300"))
FORMAT = 3          # of the folders in STORE: another number makes them anew
STATE = ("level", "gRandom", "rand", "x", "y", "z", "particleRandom", "swooshRandom")
AFTER = 8           # the console shows a picture this many retraces after its end at most
CELLS, PIXELS = float(os.environ.get("CELLS", "1")), 0.3


class Place:
    def __init__(self, name, tape, warp, retraces):
        self.name, self.tape, self.warp = name, tape, warp.split()
        self.retraces = [int(r) for r in retraces.split(",")]
        self.reference, self.out = os.path.join(STORE, name), os.path.join(OUT, name)
        self.known = []         # (retrace or None, rectangle)


def read_places():
    lines = [[s.strip() for s in line.split("|")] for line in open(HERE + "/places.txt") if line.strip() and not line.startswith("#")]
    known = [line[1:] for line in lines if line[0] == "known"]
    lines = [line for line in lines if line[0] != "known"]
    named = [line[0] for line in lines]
    others = [n for n in open(ROOT + "/tests/levels/levels.txt").read().split() if n not in named]
    places = [Place(n, line[1], line[2].replace("*", n), *line[3:]) for line in lines for n in (others if line[0] == "*" else [line[0]])]
    for name, retrace, rectangle in known:
        place = next(p for p in places if p.name == name)
        place.known.append((None if retrace == "*" else int(retrace), [int(x) for x in rectangle.split(",")]))
    return places


def old_memory(image):
    """The enemies that do not begin in the reference, because CEnemy::Setup finds old memory in their state (tests/state/state_run.cpp): they are still in
    state 0, and the phase, which is also old memory, or the one before it is not 0. The offsets are those of the console (enemy_class.h, actor_base.h)."""
    vtable = int(re.search(r"^CEnemy__vtable = \S+:0x(\w+);", open(ROOT + "/config/G2FE78/symbols.txt").read(), re.M)[1], 16)
    words = np.fromfile(image, dtype=">u4")
    objects = np.nonzero(words == vtable)[0] - 0x30 // 4
    objects = objects[(objects >= 0) & (objects + 0x940 // 4 < len(words))]
    serial, state, phase, before = (words[objects + offset // 4] for offset in (0x110, 0x928, 0x934, 0x93C))
    old = (state == 0) & ((phase != 0) | (before != 0))
    return ",".join(f"{n}={int(p)}" if p else str(n) for n, p in sorted(zip(serial[old], phase[old].astype(np.int32))))


def read_state(path):
    """retrace -> what is compared of it"""
    with open(path) as f:
        head = f.readline().rstrip("\n").split("\t")
        where = [head.index(c) for c in STATE]
        lines = [line.rstrip("\n").split("\t") for line in f]
    return {int(cells[0]): [cells[w] for w in where] for cells in lines if len(cells) == len(head)}


def tape(place):
    """The file of a tape: of the reference, or one that tapes.py makes."""
    if "-" not in place.tape:
        return f"{REF}/tapes/{place.tape}.t2rec"
    return f"{STORE}/tapes/{place.tape}.t2rec"


def record(place):
    """The pictures and the state of the reference, once. Returns what went wrong."""
    folder = place.reference
    program = open(REF + "/bin/tak2.sha1").read().split()[0]
    digest = hashlib.sha1(open(tape(place), "rb").read()).hexdigest()
    made_from = f"{FORMAT} {program} {place.tape} {place.warp} {place.retraces}" + (f" {digest}" if "-" in place.tape else "")
    try:
        if open(folder + "/made_from").read() == made_from:
            return None
    except OSError:
        pass
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    command = [ROOT + "/reference/shots.sh", folder, ",".join(map(str, place.retraces)), "--replay", tape(place),
               "--frames", str(place.retraces[-1] + 10), "--msaa", "1", "--aniso", "0", "--look", "off", "--ref-out", folder]
    if place.warp:
        command += ["--goto-level", *place.warp, "--ref-dumps", "loaded:" + place.warp[0]]
    subprocess.run(command, env=dict(os.environ, REF=REF, TAK2_ROUNDING="unfused", LIMIT="300"), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    missing = [r for r in place.retraces if not os.path.exists(f"{folder}/s{r:05d}.png")]
    if missing or place.retraces[-1] not in read_state(folder + "/state.tsv"):
        return f"{place.name}: the reference has not come to its end, pictures are missing at {missing or 'no retrace'}; see {folder}/log"
    with open(folder + "/old_memory", "w") as f:
        f.write(old_memory(f"{folder}/dumps/loaded_{place.warp[0]}.mem") if place.warp else "")
    for name in os.listdir(folder):         # large, and nobody needs them
        if name in ("script.tsv", "files.tsv"):
            os.remove(f"{folder}/{name}")
    shutil.rmtree(folder + "/dumps")
    with open(folder + "/made_from", "w") as f:
        f.write(made_from)
    return None


def play(place, shots):
    """Runs the game and has it write the pictures from each of `shots` on. Returns what went wrong."""
    shutil.rmtree(place.out, ignore_errors=True)
    os.makedirs(place.out)
    cache = f"{ROOT}/build/pictures/cache/{place.name}"      # one for each program that runs at the same time
    os.makedirs(cache, exist_ok=True)
    program = [*RUNNER, BUILD + "/place_run"]
    if os.path.exists(program[0] + ".exe"):         # a Windows build, under Wine; cmd, because Wine kills a program whose graphics driver takes long to end
        program = ["wine", "cmd", "/c", program[0] + ".exe"]
    command = [*program, ISO, tape(place), str(max(shots) + AFTER + 2), place.out, "--size", "960", "720", "--cache", cache,
               "--shots", ",".join(f"{s}-{s + AFTER}" for s in shots)]
    if place.warp:
        command += ["--goto", *place.warp]
    old = open(place.reference + "/old_memory").read()
    if old:
        command += ["--old-memory", old]
    env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")}
    if program[0] == "wine":
        command = program[:3] + ["Z:" + a.replace("/", "\\") if a.startswith("/") else a for a in command[3:]]
        env.setdefault("WINEDEBUG", "-all")
    code = f"none after {LIMIT} s"
    with open(place.out + "/log", "w") as log:
        try:
            code = subprocess.run(command, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=LIMIT).returncode
        except subprocess.TimeoutExpired:
            pass
    text = open(place.out + "/log", errors="replace").read()
    fault = re.search(r".*(runtime error:|ERROR: Add|picture_run:|overrun).*", text)
    if code == 0 and not fault:
        return None
    last = text.strip().splitlines()[-1:] or ["it wrote nothing"]
    return f"exit code {code}: {(fault[0] if fault else last[0])[:160]}"


def same(a, b):
    """Tak's place may differ a little: the console's compiler has changed the order of sums."""
    return a and b and all(x == y or i in (3, 4, 5) and "-" not in (x, y) and abs(float(x) - float(y)) < 0.01 for i, (x, y) in enumerate(zip(a, b)))


def shift(theirs, ours, retrace):
    """How many retraces later this run has the state of the reference; None if it never has it."""
    for s in sorted(range(-900, 901), key=abs):
        if all(same(theirs.get(retrace + k), ours.get(retrace + s + k)) for k in range(-6, 1)):
            return s
    return None


def load(path):
    return np.asarray(Image.open(path).convert("RGB")).astype(int)


def difference(a, b):
    """The largest difference of the mean colours of the cells, and the percentage of the pixels that differ by more than 8 of 255."""
    cells = abs((a - b).reshape(6, 120, 8, 120, 3).mean((1, 3))).max()
    return cells, (abs(a - b).max(2) > 8).mean() * 100


def check(place):
    """One row for each picture: name, retrace, good or BAD, numbers and a note."""
    fault = play(place, place.retraces)
    if fault:
        return [(place.name, "-", "BAD", fault)]
    theirs, ours = (read_state(folder + "/state.tsv") for folder in (place.reference, place.out))
    shifts = {r: shift(theirs, ours, r) for r in place.retraces}
    if any(shifts.values()):        # once more, with the pictures at the right time
        fault = play(place, [r + (shifts[r] or 0) for r in place.retraces])
        if fault:
            return [(place.name, "-", "BAD", fault)]
    rows = []
    for r in place.retraces:
        if shifts[r] is None:
            parted = next((n for n in sorted(theirs) if not same(theirs[n], ours.get(n))), r)
            rows.append((place.name, r, "BAD", f"the run never has the state of the reference; it is another one from retrace {parted} on"))
            continue
        a, best = load(f"{place.reference}/s{r:05d}.png"), None
        for n in range(r + shifts[r], r + shifts[r] + AFTER + 1):
            path = f"{place.out}/f{n:05d}.ppm"
            if not os.path.exists(path):
                continue
            b = load(path)
            for retrace, (left, top, right, bottom) in place.known:
                if retrace in (None, r):
                    b[top:bottom, left:right] = a[top:bottom, left:right]
            found = (*difference(a, b), b)
            best = min(best, found, key=lambda x: x[1]) if best else found
        if not best:
            rows.append((place.name, r, "BAD", "the game has ended no picture in this time"))
            continue
        cells, pixels, b = best
        good = cells <= CELLS and pixels <= PIXELS
        rows.append((place.name, r, "good" if good else "BAD", f"cells within {cells:.2f}, {pixels:.2f} % of the pixels off" + (f", {shifts[r]:+d} retraces" if shifts[r] else "")))
        if not good:
            Image.fromarray(np.concatenate([a, b, np.minimum(abs(a - b) * 8, 255)], 1).astype(np.uint8)).save(f"{place.out}/bad_{r}.png")
    if all(row[2] == "good" for row in rows):
        for name in os.listdir(place.out):
            if name.endswith(".ppm"):
                os.remove(os.path.join(place.out, name))
    return rows


def main():
    names = sys.argv[1:]
    places = [p for p in read_places() if not names or p.name in names]
    if not places:
        sys.exit("places.py: none of these names is in places.txt")
    if not os.path.exists(REF + "/bin/tak2.sha1"):
        sys.exit(f"places.py: there is no reference in {REF}. Make it with reference/build.sh and set REF.")
    os.makedirs(STORE, exist_ok=True)
    os.makedirs(OUT, exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(JOBS) as pool:
        with open(STORE + "/lock", "w") as lock:        # several clones share the folder
            fcntl.flock(lock, fcntl.LOCK_EX)
            os.makedirs(STORE + "/tapes", exist_ok=True)
            for place in places:
                if "-" in place.tape:
                    tapes.make(place.tape, REF + "/tapes/ST1D1.t2rec", tape(place))
            with concurrent.futures.ThreadPoolExecutor(min(JOBS, 4)) as few:        # each takes up to 2 GB
                faults = [f for f in few.map(record, places) if f]
        if faults:
            sys.exit("\n".join(faults))
        rows = [row for result in pool.map(check, places) for row in result]
    with open(OUT + "/result.tsv", "w") as f:
        f.writelines("\t".join(map(str, row)) + "\n" for row in rows)
    bad = [row for row in rows if row[2] != "good"]
    for row in bad[:40]:
        print(row[2], row[0], row[1], row[3], sep="  ")
    if bad:
        print(f"sheets of the bad ones: {OUT}/NAME/bad_RETRACE.png")
    print(f"{len(rows) - len(bad)} of {len(rows)} pictures at {len(places)} places as in the reference")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
