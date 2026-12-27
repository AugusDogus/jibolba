#!/usr/bin/env python3
"""gaps.py FILE [--from S] [--to S] [--least SHARE]: how evenly pictures came.

FILE has a line for each picture with times in ms: --pace-log of jibolba (the third number of four, when it was handed to the screen), or the first number of
a line, from a layer that logs vkQueuePresentKHR. --from and --to count seconds from the first picture.
With --least the exit code is 1 if a smaller share (in %) of the gaps lies within 14 to 19 ms, for 60 pictures a second, or 31 to 36 ms, for 30.
"""
import argparse


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("file")
    parser.add_argument("--from", dest="start", type=float, default=0)
    parser.add_argument("--to", type=float, default=1e9)
    parser.add_argument("--least", type=float)
    a = parser.parse_args()
    rows = [line.split() for line in open(a.file) if line.strip() and line[0] != "#"]
    if rows and len(rows[-1]) != len(rows[0]):
        rows.pop()                      # the program was stopped while it wrote
    times = [float(r[2] if len(r) >= 4 else r[0]) for r in rows]
    times = [t for t in times if a.start * 1000 <= t - times[0] <= a.to * 1000]
    gaps = [b - c for b, c in zip(times[1:], times)]
    if len(gaps) < 2:
        raise SystemExit("too few pictures")
    order = sorted(gaps)
    middle = order[len(order) // 2]
    low, high = (14, 19) if middle < 25 else (31, 36)
    share = lambda f: 100 * sum(1 for g in gaps if f(g)) / len(gaps)
    good = share(lambda g: low <= g <= high)
    print(f"{len(gaps)} gaps in {(times[-1] - times[0]) / 1000:.1f} s, middle {middle:.2f} ms, 1 % below {order[len(order) // 100]:.1f}, 1 % above {order[-1 - len(order) // 100]:.1f}, "
          f"longest {order[-1]:.0f}; {good:.1f} % within {low} to {high}, {share(lambda g: g < low):.1f} % shorter, {share(lambda g: g > high):.1f} % longer")
    if a.least is not None and good < a.least:
        raise SystemExit(1)


main()
