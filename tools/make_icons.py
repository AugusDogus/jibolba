#!/usr/bin/env python3
"""make_icons.py: writes assets/icon.png in the sizes that systems ask for into assets/icon.ico (Windows, and the window on Linux) and assets/icon.icns (macOS).
For whoever changes the picture; a build takes the finished files. Needs ImageMagick 7."""
import os
import struct
import subprocess

ASSETS = os.path.realpath(os.path.join(os.path.dirname(os.path.realpath(__file__)), "../assets"))


def png(size, side=None):
    """The picture with SIDE pixels in the middle of SIZE transparent ones."""
    side = side or size
    return subprocess.run(["magick", f"{ASSETS}/icon.png", "-filter", "Lanczos", "-resize", f"{side}x{side}", "-background", "none", "-gravity", "center",
                           "-extent", f"{size}x{size}", "-strip", "-define", "png:compression-level=9", "png32:-"], stdout=subprocess.PIPE, check=True).stdout


def ico():
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    pictures = [png(size) for size in sizes]
    head, at = struct.pack("<3H", 0, 1, len(sizes)), 6 + 16 * len(sizes)
    for size, picture in zip(sizes, pictures):
        head += struct.pack("<4B2H2I", size % 256, size % 256, 0, 0, 1, 32, len(picture), at)       # 256 is written as 0
        at += len(picture)
    return head + b"".join(pictures)


def icns():
    # On a Mac the tile takes 824 of 1024 pixels.
    # 32 and 64 are 16 and 32 points on a screen with two pixels for a point, and so on; other screens make those smaller
    kinds = [("ic11", 32), ("ic12", 64), ("ic07", 128), ("ic13", 256), ("ic08", 256), ("ic14", 512), ("ic09", 512)]
    parts = [(kind, png(size, round(size * 824 / 1024))) for kind, size in kinds]
    body = b"".join(kind.encode() + struct.pack(">I", 8 + len(picture)) + picture for kind, picture in parts)
    return b"icns" + struct.pack(">I", 8 + len(body)) + body


for name, content in ("icon.ico", ico()), ("icon.icns", icns()):
    with open(f"{ASSETS}/{name}", "wb") as f:
        f.write(content)
