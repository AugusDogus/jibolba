#!/usr/bin/env python3
"""look_opening.py IMAGE OUT [BUILD]: whoever can act can look around, from a new game on. Exit code 0: all good.
Plays the known way through the opening (tests/routes, route_run) and adds a mouse to it: in the cage, in the first fight, in the lesson about looking around, which
must neither end before the player has looked nor stay when he has, and on a ledge; and in a rift, where a script has a camera of its own."""
import math, os, struct, subprocess, sys

image, out = sys.argv[1], sys.argv[2]
build = sys.argv[3] if len(sys.argv) > 3 else "build/native/opt"
FOLLOW, SCENE, LEDGE, B, FORWARD = 10, 4, 10, 0x200, (0, 100)
NOBODY = struct.pack(">10xbx", -1) * 3
LAST = 45                   # retraces that a turn takes
SOON = 5                    # until a picture shows it
bad = 0


def run(program, *arguments):
    done = subprocess.run([os.path.join(build, program), image, *arguments], capture_output=True, text=True)
    if done.returncode:
        sys.exit(f"look_opening: {program} failed: " + (done.stderr or done.stdout)[-300:])


def card():
    path = os.path.join(out, "card.raw")
    if os.path.exists(path):
        os.remove(path)
    return path


def known(name):
    """The input of a known way: the first controller in each retrace."""
    tape = os.path.join(out, name + ".t2rec")
    routes = ["tests/routes/story/00_start.txt", {"lesson": "tests/routes/looking/lesson.txt", "story": "tests/routes/story/01_ST1N1.txt"}[name]]
    run("route_run", *routes, "--play", "--movies", "blank", "--card", card(), "--tape", tape)
    data = open(tape, "rb").read()
    if data[:7] != b"T2REC2\n":
        sys.exit("look_opening: a tape of another kind than expected")
    records = (data[at:at + 18] for at in range(11, len(data), 18))
    return {struct.unpack("<I", r[:4])[0]: r[4:16] for r in records}


def play(name, pads, looks, last, *options):
    """What the camera does: retrace -> camera, mode, direction in degrees, whether he can act, the way he turns to."""
    records = []
    for at in sorted(set(pads) | set(looks)):
        if at <= last:
            turn = [round(v * 65536 / 360) for v in looks.get(at, (0, 0))]
            records.append(struct.pack("<I", at) + pads.get(at, bytes(12)) + NOBODY + struct.pack("<hh", *turn) + bytes(12))
    tape, view = os.path.join(out, name + "_mouse.t2rec"), os.path.join(out, name + ".tsv")
    with open(tape, "wb") as f:
        f.write(b"T2REC4\n" + struct.pack("<I", len(records)) + b"".join(records))
    run("tape_run", tape, str(last), out, "--view", view, *options)
    rows = {}
    for line in open(view).read().split("\n")[1:]:
        if line:
            v = line.split("\t")
            rows[int(v[0])] = (int(v[1]), int(v[2]), math.degrees(math.atan2(float(v[6]), float(v[8]))), int(v[13]), math.degrees(float(v[12])))
    return rows


def turn(at, right):
    return {at + i: (right / LAST, 0) for i in range(LAST)}


def off(a, b):
    return abs((a - b + 180) % 360 - 180)


def expect(what, good, found=""):
    global bad
    if not good:
        print(f"BAD  look_opening: {what} {found}".rstrip())
        bad = 1


def expect_turn(where, rows, at, right, near=1.0):
    before, after = rows[at - 1][2], rows[at + LAST + SOON][2]
    expect(f"{where}: he cannot act there, so this proves nothing", rows[at][3])
    expect(f"{where}: the view", off(before - right, after) < near, f"goes from {before:.1f} to {after:.1f} and not to {before - right:.1f}")


os.makedirs(out, exist_ok=True)

lesson = known("lesson")
end = max(lesson)
rows = play("without", lesson, {}, end, "--movies", "blank", "--card", card())
starts = [t for t in sorted(rows) if rows[t][3] and t - 1 in rows and rows[t - 1][0] == SCENE and rows[t][0] == FOLLOW]
taught = max(t for t in rows if rows[t][3] and t < end) + 1          # the lesson has taken the controls away and waits
expect("the way does not end in the lesson", not rows[end][3] and rows[end][0] == FOLLOW and end - taught > 200)
blow = struct.pack(">H10x", B)
for where, at in (("the cage", starts[0] + 60), ("the first fight", starts[1] + 130)):
    pads = {t: p for t, p in lesson.items() if t < at}
    pads.update({t: blow for t in range(at, at + 240) if (t - at) % 24 < 6})
    seen = play(where.split()[-1], pads, {**turn(at, 90), **turn(at + 100, -90)}, at + 200, "--movies", "blank", "--card", card())
    expect_turn(where, seen, at, 90)
    expect_turn(where + ", back", seen, at + 100, -90)

direction = rows[end][2]
JUJU = -52                  # the middle of the directions with which the script is content
looks = {**turn(end + 1, 15), **turn(end + 101, direction - 15 - JUJU)}
seen = play("lesson_seen", lesson, looks, end + 400, "--movies", "blank", "--card", card())
expect("the lesson: a small turn", off(direction - 15, seen[end + 90][2]) < 1, f"leads to {seen[end + 90][2]:.1f}")
expect("the lesson ends before he has looked at the Dream Juju", not seen[end + 90][3])
expect("the lesson: he looks at the Dream Juju, and it does not end", seen[end + 400][3])

story = known("story")
rows = play("story_without", story, {}, 26000, "--movies", "blank", "--card", card())
ledge = min(t for t in rows if t > 13000 and rows[t][1] == LEDGE)
at = ledge + 30             # he pulls himself up, and the script says where the camera shall look
seen = play("ledge", story, {at + i: (2, 0) for i in range(20)}, at + 60, "--movies", "blank", "--card", card())
expect("a ledge: he does not climb there", seen[at + 20][1] == LEDGE)
expect("a ledge: the view", off(seen[at + 20 + SOON][2], seen[at - 1][2] - 40) < 2, f"goes from {seen[at - 1][2]:.1f} to {seen[at + 20 + SOON][2]:.1f}")

at = 900
forward = struct.pack(">Hbb8x", 0, *FORWARD)
seen = play("rift", {t: forward for t in range(at + 160, at + 200)}, turn(at, 90), at + 200, "--level", "ST2RWB")
expect_turn("a rift", seen, at, 90)
expect("a rift: the view does not stay", off(seen[at + 60][2], seen[at + 155][2]) < 0.1)
expect("a rift: he does not go by the view", off(seen[at + 170][4], seen[at + 170][2]) < 2, f"but to {seen[at + 170][4]:.1f} with the view at {seen[at + 170][2]:.1f}")
if not bad:
    print("good look_opening")
sys.exit(bad)
