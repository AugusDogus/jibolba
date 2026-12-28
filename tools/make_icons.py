#!/usr/bin/env python3
"""make_icons.py: draws assets/icon.svg in the sizes that systems ask for and writes assets/icon.ico (Windows, and the window on Linux) and assets/icon.icns
(macOS). For whoever changes the drawing; a build takes the finished files. Needs rsvg-convert (librsvg)."""
import os
import struct
import subprocess

ASSETS = os.path.realpath(os.path.join(os.path.dirname(os.path.realpath(__file__)), "../assets"))
SVG = open(f"{ASSETS}/icon.svg").read()


def png(size, svg=SVG):
    return subprocess.run(["rsvg-convert", "-w", str(size), "-h", str(size)], input=svg.encode(), stdout=subprocess.PIPE, check=True).stdout


def ico():
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    pictures = [png(size) for size in sizes]
    head, at = struct.pack("<3H", 0, 1, len(sizes)), 6 + 16 * len(sizes)
    for size, picture in zip(sizes, pictures):
        head += struct.pack("<4B2H2I", size % 256, size % 256, 0, 0, 1, 32, len(picture), at)       # 256 is written as 0
        at += len(picture)
    return head + b"".join(pictures)


def icns():
    # On a Mac the tile takes 824 of 1024 pixels; in the drawing it takes 240 of 256.
    side = 240 * 1024 / 824
    svg = SVG.replace('viewBox="0 0 256 256"', f'viewBox="{128 - side / 2} {128 - side / 2} {side} {side}"')
    assert svg != SVG
    # 32 and 64 are 16 and 32 points on a screen with two pixels for a point, and so on; other screens make those smaller
    kinds = [("ic11", 32), ("ic12", 64), ("ic07", 128), ("ic13", 256), ("ic08", 256), ("ic14", 512), ("ic09", 512), ("ic10", 1024)]
    parts = [(kind, png(size, svg)) for kind, size in kinds]
    body = b"".join(kind.encode() + struct.pack(">I", 8 + len(picture)) + picture for kind, picture in parts)
    return b"icns" + struct.pack(">I", 8 + len(body)) + body


for name, content in ("icon.ico", ico()), ("icon.icns", icns()):
    with open(f"{ASSETS}/{name}", "wb") as f:
        f.write(content)
