#!/usr/bin/env python3
"""compare_files.py LOG REFERENCE [--level | --from RETRACE] [--timing]: the operations of disc and auxiliary memory in the order of the reference.

LOG        files.tsv of the native port (DiscLog__Open)
REFERENCE  folder of a tape of the reference (reference/README.md), with files.tsv and events.tsv
--level    LOG comes from "disc_run --level": what the start of the engine and the loading of the level do, against the same two parts of the reference
--from N   only from retrace N on
--timing   the retraces have to be equal, too, and the waiting calls from the first operation on
Exit code 0: equal as far as the shorter one goes, and LOG reaches the end of the reference unless --level is given."""
import argparse
import os
import sys

KEYS = ("what", "name", "offset", "length", "result")


def read(path):
    with open(path, encoding="latin-1") as f:
        head = f.readline().rstrip("\n").split("\t")
        return [dict(zip(head, line.rstrip("\n").split("\t"))) for line in f]


def text(row):
    return "\t".join(row[k] for k in ("retrace", "waits") + KEYS)


def compare(ours, theirs, what, timing=False):
    n = 0
    for n, (a, b) in enumerate(zip(ours, theirs)):
        keys = KEYS
        same = all(a[k] == b[k] for k in keys)
        if same and timing:
            same = a["retrace"] == b["retrace"] and int(a["waits"]) - int(ours[0]["waits"]) == int(b["waits"]) - int(theirs[0]["waits"])
        if not same:
            print(f"{what}: operation {n + 1} differs\n  native    {text(a)}\n  reference {text(b)}")
            return False
    if len(ours) != len(theirs):
        longer, name = (ours, "native") if len(ours) > len(theirs) else (theirs, "reference")
        n = min(len(ours), len(theirs))
        print(f"{what}: {n} operations are equal, then only the {name} side goes on\n  {text(longer[n])}")
        return False
    print(f"{what}: all {len(ours)} operations are equal")
    return True


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("log")
    p.add_argument("reference")
    p.add_argument("--level", action="store_true")
    p.add_argument("--from", dest="first", type=int, default=0)
    p.add_argument("--timing", action="store_true")
    a = p.parse_args()
    ours, theirs = read(a.log), read(os.path.join(a.reference, "files.tsv"))
    if not a.level:
        ours, theirs = ([r for r in rows if int(r["retrace"]) >= a.first] for rows in (ours, theirs))
        return compare(ours, theirs, "tape", a.timing)
    mark = next(i for i, r in enumerate(ours) if r["what"] == "event")
    level = ours[mark]["name"]
    events = read(os.path.join(a.reference, "events.tsv"))
    opened = [r["retrace"] for r in events if r["event"] == "open"]
    level_opened = [r["retrace"] for r in events if r["event"] == "open" and r["argument"].lower() == level.lower()]
    if not level_opened:
        sys.exit(f"{a.reference} does not load {level}")
    start = compare(ours[:mark], [r for r in theirs if r["retrace"] == opened[0]], "start of the engine")
    return compare(ours[mark + 1:], [r for r in theirs if r["retrace"] == level_opened[-1]], level) and start


sys.exit(0 if main() else 1)
