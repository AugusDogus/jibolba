"""Tapes that wander: input made from a number, for places that the tapes of the reference do not reach (places.txt). Made anew they are the same.

    menus-N     through the main menu, its pages and the choice of a Dinky game, from 900 on
    pause-N     the way of the tape ST1D1 up to the warp, nothing pressed, pause at 2500, then through the pages of the pause menu
    ride-N      the same way, then forwards with turns, jumps and weapons, from 1560 on; START and A at 1900 end a cutscene, or a pause that START has made
    temple-N    as a player gets into a Dinky game: the main menu, its cheat for all of them, the temple, one player, free play, game N of LevelId from
                Phoenix Fight on, which begins at 2360, and from there on as in ride
"""
import math
import struct

LEFT, RIGHT, DOWN, UP, R, L, A, B, X, Y, START = 1, 2, 4, 8, 0x20, 0x40, 0x100, 0x200, 0x400, 0x800, 0x1000
HEAD = b"T2REC2\n"


class Dice:
    """Numbers of our own, because those of Python may change from one version to the next."""
    def __init__(self, seed):
        self.state = seed * 7919 + 1

    def below(self, n):
        self.state = (self.state * 1103515245 + 12345) & 0x7FFFFFFF
        return (self.state >> 12) % n

    def pick(self, values):
        return values[self.below(len(values))]


def pad(buttons=0, x=0, y=0, trigger=0):
    return struct.pack(">Hbbbb", buttons, x, y, 0, 0) + bytes([trigger, 0, 0, 0, 0, 0])


def read(path):
    data = open(path, "rb").read()
    records = (data[at:at + 18] for at in range(len(HEAD) + 4, len(data), 18))
    return {struct.unpack("<I", r[:4])[0]: r[4:16] for r in records}


def write(path, records):
    with open(path, "wb") as f:
        f.write(HEAD + struct.pack("<I", len(records)))
        for retrace in sorted(records):
            f.write(struct.pack("<I", retrace) + records[retrace] + b"\0\0")


def press(records, retrace, button):
    for i in range(4):
        records[retrace + i] = pad(button)


def wander(records, dice, retrace, end, buttons):
    while retrace < end:
        press(records, retrace, dice.pick(buttons))
        retrace += dice.pick([24, 24, 24, 48, 72])


def ride(records, dice, retrace, end):
    while retrace < end:
        length, held = 12 + dice.below(58), 3 + dice.below(27)
        angle = math.radians(90 + dice.below(91) - 45 if dice.below(5) else dice.below(360))
        button = dice.pick([A, A, B, B, X, Y, 0, 0]) | (L if dice.below(8) == 0 else 0)
        for i in range(min(length, end - retrace)):
            now = button if i < held else button & L
            records[retrace + i] = pad(now, round(100 * math.cos(angle)), round(100 * math.sin(angle)), 200 if button & L else 0)
        retrace += length


def make(name, first, path):
    """Writes the tape `name` to `path`; `first` is the tape ST1D1 of the reference."""
    kind, seed = name.split("-")
    dice, end = Dice(int(seed)), 5000
    start = 860 if kind in ("menus", "temple") else 1560
    records = {r: p for r, p in read(first).items() if r < start}
    records.update((r, pad()) for r in range(start, end))
    if kind == "menus":
        wander(records, dice, 900, end - 100, [UP, DOWN, DOWN, LEFT, RIGHT, A, A, A, B])
    elif kind == "pause":
        for retrace in (1900, 2300, 2500):
            press(records, retrace, START)
        wander(records, dice, 2560, end - 100, [UP, DOWN, DOWN, LEFT, RIGHT, A, A, A, B, START])
    elif kind == "ride":
        ride(records, dice, start, end)
        records.update((r, pad()) for r in range(1880, 1960))      # the stick would choose something else in the menu
        press(records, 1900, START)
        press(records, 1930, A)
    elif kind == "temple":
        for i, button in enumerate([L, R, X, Y, R, B, B, X]):       # kCheatDinkyGames
            press(records, 900 + 8 * i, button)
        for retrace, button in ((1010, DOWN), (1050, RIGHT), (1090, A), (1490, START), (1540, A), (1580, RIGHT), (1595, A), (1650, A)):
            press(records, retrace, button)
        for i in range(int(seed)):
            press(records, 2010 + 16 * i, RIGHT)
        press(records, 2290, A)
        ride(records, dice, 2360, end)
    else:
        raise ValueError(f"no tape is called {name}")
    write(path, records)
