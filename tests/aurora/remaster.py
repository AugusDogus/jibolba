#!/usr/bin/env python3
"""Play the same tape with the optional art, without it and across changes.

Usage and environment as for look.py. Needs picture_run and the reference
ST1D1 tape. Run serially so the six starts can share a private shader cache.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

import numpy as np
from PIL import Image

from places import BUILD, ISO, REF, ROOT

SCENES = {
    # Forest, mountain, reflected sky, two players and a close-up.
    "ST1D1": (960, 540, "16:9", 4),
    "ST2RAA": (960, 720, "4:3", 4),
    "ST1N1": (1260, 540, "21:9", 1),
    # The catapult and its wheels must also switch on their halfway poses.
    "ST1N4": (960, 540, "16:9", 4),
    "D_KrashKourse": (960, 540, "16:9", 4),
    "d_Pult": (960, 540, "16:9", 4),
    "ST2MJINT": (960, 540, "16:9", 1),
}
EARLY, SWITCH, LATE = 1750, 1900, 2700


def run(folder, level, name, remaster, *, switch=False, between=False):
    width, height, aspect, samples = SCENES[level]
    out = folder / (level + "-" + name)
    out.mkdir()
    look = f"full,msaa={samples}"
    art = look + ",remaster"
    command = [
        Path(BUILD) / "picture_run", ISO, Path(REF) / "tapes/ST1D1.t2rec", str(LATE + 10), out,
        "--goto", level, "1500", "--shots", f"{EARLY},{LATE}", "--aspect", aspect,
        "--size", str(width), str(height), "--cache", folder, "--look", art if remaster else look,
    ]
    if switch:
        command += ["--change-look", str(SWITCH), look if remaster else art]
    if between:
        command.append("--60")
    env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")}
    env["SDL_AUDIO_DRIVER"] = "dummy"
    result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=env, timeout=300)
    if result.returncode or "that could not be made so 0" not in result.stdout or "Validation Error" in result.stdout:
        raise SystemExit(f"{level} {name} failed with exit {result.returncode}\n{result.stdout}")
    return out


def check(folder, level):
    off = run(folder, level, "off", False)
    on = run(folder, level, "on", True)
    enter = run(folder, level, "enter", False, switch=True)
    leave = run(folder, level, "leave", True, switch=True)
    normal = run(folder, level, "off60", False, between=True)
    smooth = run(folder, level, "on60", True, between=True)
    state = (off / "state.tsv").read_bytes()
    for out in (on, enter, leave, normal, smooth):
        if state != (out / "state.tsv").read_bytes():
            raise SystemExit(f"{out.name} changed gameplay state")

    for tick in (EARLY, LATE):
        file = f"f{tick:05}.ppm"
        for out, expected in ((enter, off if tick < SWITCH else on), (leave, on if tick < SWITCH else off),
                              (normal, off), (smooth, on)):
            if (out / file).read_bytes() != (expected / file).read_bytes():
                raise SystemExit(f"{out.name} at {tick} differs from {expected.name}")

    for first, second, suffix in ((off, on, ""), (normal, smooth, "b")):
        file = f"f{LATE:05}{suffix}.ppm"
        a, b = (np.asarray(Image.open(d / file)) for d in (first, second))
        views = 2 if level in ("D_KrashKourse", "d_Pult") else 1
        for i, change in enumerate(np.split(np.any(a != b, axis=2), views)):
            if change.mean() < 0.01:
                raise SystemExit(f"{second.name} has no visible remaster in view {i+1}")
        if a.max() == 0 or b.max() == 0:
            raise SystemExit(f"{level} has a blank {file}")
    print(f"good {level}, state, both switches and intermediate pictures", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("levels", nargs="*", metavar="LEVEL")
    levels = parser.parse_args().levels or SCENES
    if any(level not in SCENES for level in levels):
        parser.error("choose from " + ", ".join(SCENES))
    target = Path(ROOT) / "build/pictures"
    target.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="remaster-", dir=target) as name:
        for level in levels:
            check(Path(name), level)
