#!/usr/bin/env python3
"""compare_files.py LOG REFERENCE [--level | --from RETRACE] [--timing | --apart]: the operations of disc and auxiliary memory in the order of the reference.

LOG        files.tsv of the native port (DiscLog__Open)
REFERENCE  folder of a tape of the reference (reference/README.md), with files.tsv and events.tsv
--level    LOG comes from "disc_run --level": what the start of the engine and the loading of the level do, against the same two parts of the reference
--from N   only from retrace N on
--timing   the retraces and the numbers of waiting calls have to be equal, too
--apart    three orders instead of one, because sound and pictures may be a retrace apart: the streams of speech (.dsp files and their two buffers in
           the auxiliary memory), the music, and everything else. The questions for the state of the music are left out.
           One side may have more speech at the end: random numbers choose what somebody says, and when a player gets there.
Exit code 0: equal as far as the shorter one goes, and LOG reaches the end of the reference unless --level is given."""
import argparse
import os
import sys

SPEECH_BUFFERS = 0xF00000       # kStreamAram in ax_stream_2.cpp
KEYS = ("what", "name", "offset", "length", "result")


def read(path):
    with open(path, encoding="latin-1") as f:
        head = f.readline().rstrip("\n").split("\t")
        return [dict(zip(head, line.rstrip("\n").split("\t"))) for line in f]


def apart(rows):
    """The three orders. A callback of the auxiliary memory belongs to the oldest transfer without one."""
    orders = {"speech": [], "music": [], "files": []}
    transfers = []
    for r in rows:
        if r["what"] == "callback" and r["name"] == "?":
            continue
        name = r["name"].lower()
        if r["what"] in ("to_aram", "from_aram"):
            order = "speech" if int(r["offset"]) >= SPEECH_BUFFERS else "files"
            transfers.append(order)
        elif r["what"] == "callback" and name == "aram":
            order = transfers.pop(0) if transfers else "files"
        else:
            order = "speech" if name.endswith(".dsp") else "music" if name.endswith(".adp") else "files"
        orders[order].append(r)
    return orders


def text(row):
    return "\t".join(row[k] for k in ("retrace", "waits") + KEYS)


def compare(ours, theirs, what, timing=False, end=True):
    n = 0
    for n, (a, b) in enumerate(zip(ours, theirs)):
        if any(a[k] != b[k] for k in KEYS + (("retrace", "waits") if timing else ())):
            print(f"{what}: operation {n + 1} differs\n  native    {text(a)}\n  reference {text(b)}")
            return False
    if len(ours) != len(theirs):
        longer, name = (ours, "native") if len(ours) > len(theirs) else (theirs, "reference")
        n = min(len(ours), len(theirs))
        print(f"{what}: {n} operations are equal, then only the {name} side goes on\n  {text(longer[n])}")
        return not end
    print(f"{what}: all {len(ours)} operations are equal")
    return True


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("log")
    p.add_argument("reference")
    p.add_argument("--level", action="store_true")
    p.add_argument("--from", dest="first", type=int, default=0)
    p.add_argument("--timing", action="store_true")
    p.add_argument("--apart", action="store_true")
    a = p.parse_args()
    ours, theirs = read(a.log), read(os.path.join(a.reference, "files.tsv"))
    if not a.level:
        ours, theirs = ([r for r in rows if int(r["retrace"]) >= a.first] for rows in (ours, theirs))
        if a.apart:
            theirs = apart(theirs)
            return all([compare(rows, theirs[order], order, end=order != "speech") for order, rows in apart(ours).items()])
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
