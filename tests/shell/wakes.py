#!/usr/bin/env python3
"""wakes.py FOLDER [--after S] [--seconds S] [--most N]: how often the threads of a running jibolba go to sleep and wake, a second.

FOLDER is the --folder of the program, which tells it from others. --after: seconds from the moment when it has a drawing thread. Only for Linux (/proc).
With --most the exit code is 1 if the first thread or the drawing thread wakes more often. A wait for a clock needs two to four wakes, not one for each millisecond.
"""
import argparse
import os
import time


DRAWING = "Aurora render w"     # Linux keeps 15 letters


def find(folder):
    for pid in filter(str.isdigit, os.listdir("/proc")):
        try:
            words = open(f"/proc/{pid}/cmdline", "rb").read().split(b"\0")
        except OSError:
            continue
        if words[0].endswith(b"/jibolba") and folder.encode() in words:
            return pid
    return None


def read(pid):
    threads = {}
    for thread in os.listdir(f"/proc/{pid}/task"):
        name, count = "", 0
        for line in open(f"/proc/{pid}/task/{thread}/status"):
            key, value = line.split(":", 1)
            if key == "Name":
                name = value.strip()
            elif key == "voluntary_ctxt_switches":
                count = int(value)
        ticks = open(f"/proc/{pid}/task/{thread}/stat").read().rsplit(")", 1)[1].split()
        threads[thread] = (name, count, int(ticks[11]) + int(ticks[12]))
    return threads


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder")
    parser.add_argument("--after", type=float, default=8)
    parser.add_argument("--seconds", type=float, default=10)
    parser.add_argument("--most", type=float)
    a = parser.parse_args()
    end = time.time() + 60
    while not (pid := find(a.folder)):
        if time.time() > end:
            raise SystemExit("the program does not run")
        time.sleep(0.1)
    while DRAWING not in (name for name, _, _ in read(pid).values()):
        if time.time() > end:
            raise SystemExit("the program has no drawing thread")
        time.sleep(0.1)
    time.sleep(a.after)
    before, start = read(pid), time.time()
    time.sleep(a.seconds)
    after, passed = read(pid), time.time() - start
    rows = [((count - before[t][1]) / passed, (ticks - before[t][2]) / os.sysconf("SC_CLK_TCK") / passed * 100, name, t == pid)
            for t, (name, count, ticks) in after.items() if t in before]
    for wakes, load, name, first in sorted(rows, reverse=True)[:12]:
        print(f"{wakes:7.0f} wakes a second, {load:5.1f} % of a processor, {name}{' (the first thread)' if first else ''}")
    print(f"{sum(r[0] for r in rows):7.0f} wakes a second in all, {sum(r[1] for r in rows):.1f} % of a processor")
    if a.most and max(wakes for wakes, _, name, first in rows if first or name == DRAWING) > a.most:
        raise SystemExit(1)


main()
