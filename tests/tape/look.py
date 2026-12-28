#!/usr/bin/env python3
"""look.py IMAGE OUT [BUILD]: turns the view by a tape with a mouse and looks at the camera and at Tak (tape_run --view). Exit code 0: all good.
The view turns in the picture after the movement, as far as the mouse, and Tak goes by it in the same picture; it stops at its limits, stays where it is while
the mouse rests, and what the mouse does while the game is paused is lost."""
import math, os, struct, subprocess, sys

START, UP, BACK = 0x1000, (0, 100), (0, 0)
image, out = sys.argv[1], sys.argv[2]
build = sys.argv[3] if len(sys.argv) > 3 else "build/native/opt"
FIRST = 900                 # of the tape: Tak stands in ST1D1 and the camera is behind him
records, now = [], FIRST


def add(count, button=0, stick=(0, 0), right=0.0, up=0.0):
    """The same for so many retraces; the mouse moves in the first one, in degrees. Returns when that is."""
    global now
    at = now
    for i in range(count):
        turn = struct.pack("<hh", *(round(v * 65536 / 360) if i == 0 else 0 for v in (right, up)))
        pads = struct.pack(">Hbb8x", button, *stick) + struct.pack(">10xbx", -1) * 3
        records.append(struct.pack("<I", now) + pads + turn + bytes(12))
        now += 1
    return at


rest = add(30)
turned = add(30, stick=UP, right=90)
back = add(30, stick=UP, right=-90)
high = add(30, up=-150)
low = add(30, up=170)
middle = add(60, up=-30)
paused = add(5, START)
add(40)
lost = add(20, right=120)
add(5, START)
ends = add(40)

os.makedirs(out, exist_ok=True)
tape, view = os.path.join(out, "look.t2rec"), os.path.join(out, "view.tsv")
with open(tape, "wb") as f:
    f.write(b"T2REC4\n" + struct.pack("<I", len(records)) + b"".join(records))
run = subprocess.run([build + "/tape_run", image, tape, str(now), out, "--level", "ST1D1", "--view", view], capture_output=True, text=True)
if run.returncode:
    sys.exit("look: tape_run failed: " + (run.stderr or run.stdout)[-300:])

rows = {}
for line in open(view).read().split("\n")[1:]:
    if line:
        v = line.split("\t")
        x, y, z = map(float, v[6:9])
        rows[int(v[0])] = (math.degrees(math.atan2(x, z)), math.degrees(math.asin(max(-1, min(1, y)))), math.degrees(float(v[12])))
bad = 0


def expect(what, found, wanted, near=0.1):
    global bad
    if abs((found - wanted + 180) % 360 - 180) > near:
        print(f"BAD  look: {what}: {found:.2f} and not {wanted:.2f}")
        bad = 1


begin = rows[rest + 25]
SOON = 5                    # retraces: the game reads the controllers at every second one, and makes a picture out of it
expect("the view after a turn to the right", rows[turned + SOON][0], begin[0] - 90)
expect("the way that Tak takes with it", rows[turned + SOON][2], begin[0] - 90)
expect("the view while he runs", rows[back - 1][0], begin[0] - 90)
expect("the view after the way back", rows[back + SOON][0], begin[0])
expect("the lowest view", rows[high + 25][1], -65)
expect("the highest view", rows[low + 25][1], 35)
expect("the view after half a second at rest", rows[paused - 1][1], 5)
expect("the view behind a pause", rows[ends + 35][0], begin[0])
if not bad:
    print("good look")
sys.exit(bad)
