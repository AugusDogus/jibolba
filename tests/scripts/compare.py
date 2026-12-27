#!/usr/bin/env python3
"""compare.py REFERENCE_RUN NATIVE_RUN [--from EVENT[:ARGUMENT]] [--states-from EVENT] [--need N] [--show N] [--exact] [--handles]
Compares two script logs (script.tsv) call by call and names the first one that differs, then the first retrace in which random numbers, clock or
Tak's place differ (state.tsv). The columns are described in reference/README.md.

--from      begins behind this event, its last occurrence in the reference (default: the first event of the native run)
--states-from   the same for state.tsv, if it cannot be compared from there on already
--need N    ends with 0 if at least N calls are equal before the first difference, else with 1. Without it everything has to be equal
--show N    equal calls to print in front of the difference (default 4)
--exact     decimals must be equal to the last digit. Otherwise they do not count as a difference, because the console rounds a product and a sum
            together where the port does not: 1 part in 10,000 or 0.001 is "nearly" equal, and the first call with a larger one is named
--handles   ids of effects (index and serial number in one word) may be others, but one id must always stand for the same other id. For runs that
            start in the middle of the tape, where other effects came before

"address" is an object without a name and equal to any other one."""
import argparse
import os
import re
import sys

TOKEN = re.compile(r'(?:[a-z]+:)?"(?:\\.|[^"\\])*"(?:#-?\d+)?|[^,\s][^,]*')
STATE = ["frame", "now", "ms", "gRandom", "particleRandom", "swooshRandom", "rand", "level", "x", "y", "z"]
# The next state of a generator: x * factor + summand.
GENERATORS = {"gRandom": (214013, 2531011), "particleRandom": (214013, 2531011), "swooshRandom": (214013, 2531011), "rand": (1103515245, 12345)}
# Natives that hand out or take such ids.
HANDLES = re.compile(r"Emitter|Quad|Sprite|Swoosh|Attach|Particle|Glow|Effect|Light")


def read_calls(run):
    calls = []
    for number, line in enumerate(open(os.path.join(run, "script.tsv"), encoding="latin-1"), 1):
        f = line.rstrip("\n").split("\t")
        if number > 1:
            calls.append((number, f))
    return calls


def is_event(call):
    return call[1][1] == "#"


def is_number(text):
    return re.fullmatch(r"-?\d+", text) is not None


def is_decimal(text):
    return re.fullmatch(r"-?(\d[\d.e+-]*|inf|nan)f", text) is not None


class Comparison:
    def __init__(self, exact, handles):
        self.exact, self.other_handles = exact, handles
        self.handles, self.back = {}, {}
        self.close, self.apart = 0, 0       # decimals that are equal within the tolerance, and those that are not

    def value(self, native, a, b):
        if self.other_handles and HANDLES.search(native) and is_number(a) and is_number(b) and int(a) > 0 and int(b) > 0 and max(int(a), int(b)) >= 0x10000:
            return self.handles.setdefault(a, b) == b and self.back.setdefault(b, a) == a
        if a == b:
            return True
        if is_decimal(a) and is_decimal(b) and not self.exact:
            x, y = float(a[:-1]), float(b[:-1])
            if x != x and y != y or abs(x - y) <= max(1e-3, 1e-4 * abs(x)):
                self.close += 1
            else:
                self.apart += 1
            return True
        return False

    def call(self, ref, here):
        """None if both are the same call, else what differs."""
        ref, here = ref[1], here[1]
        if ref[1] == "#" or here[1] == "#":
            return None if ref[1:] == here[1:] else "another event"
        if ref[3] != here[3] or ref[1:3] != here[1:3]:
            return "another call"
        for what, a, b in (("argument", ref[4], here[4]), ("result", ref[5], here[5])):
            a, b = TOKEN.findall(a), TOKEN.findall(b)
            if len(a) != len(b):
                return "%d %ss instead of %d" % (len(b), what, len(a))
            for i, (x, y) in enumerate(zip(a, b), 1):
                if not self.value(ref[3], x, y):
                    return "%s %d is %s instead of %s" % (what, i, y, x)
        if ref[0] != here[0]:
            return "retrace %s instead of %s" % (here[0], ref[0])
        return None


def text(call):
    return "line %d: %s" % (call[0], " | ".join(call[1]))[:300]


def start(calls, event, argument, which):
    found = [i for i, c in enumerate(calls) if is_event(c) and c[1][2] == event and (not argument or c[1][3] == argument)]
    if not found:
        sys.exit("compare.py: the %s run has no event %s %s" % (which, event, argument))
    return found[-1]


def states(run):
    rows = {}
    for line in open(os.path.join(run, "state.tsv")):
        f = line.rstrip("\n").split("\t")
        if f[0].isdigit() and len(f) >= 12:
            rows[int(f[0])] = f[1:12]
    return rows


def drawn(name, before, after):
    """How many random numbers lead from one state of a generator to the other."""
    factor, summand = GENERATORS[name]
    x, y = int(before, 16), int(after, 16)
    for n in range(100000):
        if x == y:
            return str(n)
        x = (x * factor + summand) & 0xFFFFFFFF
    return "more than 100000 (or it was set anew)"


def compare_states(ref, here, first):
    """The first retrace from `first` on in which a column differs, for each column."""
    a, b, out = states(ref), states(here), {}
    common = [r for r in sorted(b) if r > first and r in a]
    for r in common:
        for name, x, y in zip(STATE, a[r], b[r]):
            if name in out or x == y:
                continue
            if name in "xyz" and "-" not in (x, y) and abs(float(x) - float(y)) <= 0.1:
                continue
            note = ""
            if name in GENERATORS and r - 1 in a and r - 1 in b:
                i = STATE.index(name)
                note = "; numbers drawn in retrace %d: %s instead of %s" % (r - 1, drawn(name, b[r - 1][i], y), drawn(name, a[r - 1][i], x))
            out[name] = (r, x, y, note)
    return common, out


def main():
    p = argparse.ArgumentParser(usage=__doc__)
    p.add_argument("reference")
    p.add_argument("native")
    p.add_argument("--from", dest="begin")
    p.add_argument("--states-from")
    p.add_argument("--need", type=int)
    p.add_argument("--show", type=int, default=4)
    p.add_argument("--exact", action="store_true")
    p.add_argument("--handles", action="store_true")
    o = p.parse_args()
    ref, here = read_calls(o.reference), read_calls(o.native)
    if o.begin:
        event, _, argument = o.begin.partition(":")
    else:
        first = next((c for c in here if is_event(c)), None)
        if not first:
            sys.exit("compare.py: %s has no event to begin with" % o.native)
        event, argument = first[1][2:4]
    i, k = start(ref, event, argument, "reference"), start(here, event, argument, "native")
    begin = int(ref[start(ref, o.states_from, argument, "reference") if o.states_from else i][1][0])
    c, equal, found, apart, level, before = Comparison(o.exact, o.handles), 0, None, None, None, 0
    while i < len(ref) and k < len(here):
        found = c.call(ref[i], here[k])
        if found:
            break
        if c.apart and not apart:
            apart = "  after %d calls a decimal is further apart: " % equal + text(ref[i]) + "\n" + " " * 46 + "native " + text(here[k])
        equal += not is_event(ref[i])
        if is_event(ref[i]) and ref[i][1][2] == "archive":
            level, before = ref[i][1][3], equal
        i, k = i + 1, k + 1
    left = (len(ref) - i, len(here) - k)
    if not found and left[0] != left[1]:
        # The run that ends first may have stopped in the middle of a retrace; only a shorter native run is a fault.
        found = "the %s run ends here" % ("native" if left[0] else "reference")
    name = os.path.basename(os.path.normpath(o.reference))
    print("%s: from %s %s: %d calls equal%s" % (name, event, argument, equal, ", %d decimals only nearly, %d further apart" % (c.close, c.apart) if c.close or c.apart else ""))
    if level:
        print("%d of them in the last level, %s" % (equal - before, level))
    if apart:
        print(apart)
    if found:
        print("first difference in retrace %s: %s" % ((ref[i] if i < len(ref) else ref[-1])[1][0], found))
        for call in ref[max(0, i - o.show):i]:
            print("  both       " + text(call))
        print("  reference  " + (text(ref[i]) if i < len(ref) else "(end)"))
        print("  native     " + (text(here[k]) if k < len(here) else "(end)"))
    common, out = compare_states(o.reference, o.native, begin)
    if common:
        same = [n for n in STATE if n not in out]
        print("state over retraces %d to %d: equal all the time: %s" % (common[0], common[-1], ", ".join(same) or "nothing"))
        for n, (r, x, y, note) in sorted(out.items(), key=lambda e: e[1][0]):
            print("  %-14s from retrace %d on: %s instead of %s%s" % (n, r, y, x, note))
    good = equal >= o.need if o.need is not None else not found
    sys.exit(0 if good else 1)


main()
