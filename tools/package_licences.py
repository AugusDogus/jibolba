#!/usr/bin/env python3
"""package_licences.py BUILD FOLDER: copies our licence and those of everything that a finished build has taken from the store of the libraries
(extern/dependency_cache.cmake) into FOLDER. For the scripts that make packages."""
import os
import re
import shutil
import sys

ROOT = os.path.realpath(os.path.join(os.path.dirname(os.path.realpath(__file__)), ".."))


def licences(build, folder):
    """Gives the names of the libraries for which no licence file was found."""
    shutil.copy(f"{ROOT}/LICENSE", f"{folder}/LICENSE.txt")
    shutil.copy(f"{ROOT}/THIRD_PARTY.md", f"{folder}/THIRD_PARTY.md")
    shutil.copy(f"{ROOT}/src/shell/start/licence_nod.txt", f"{folder}/nod_LICENSE.txt")      # the archives of these two have none
    shutil.copy(f"{ROOT}/extern/licence_dawn.txt", f"{folder}/dawn_LICENSE.txt")
    shutil.copy(f"{ROOT}/src/options/enlarger/licence_realesrgan.txt", f"{folder}/realesrgan_LICENSE.txt")
    store = re.search(r"^JIBOLBA_DEPS:\w+=(.*)$", open(f"{build}/CMakeCache.txt").read(), re.M)[1]
    rules = open(f"{build}/build.ninja").read()
    used = set(re.findall(re.escape(store) + r"/([\w.+-]+)-[0-9a-f]{10}/", rules))
    named = {}
    for library in sorted(os.listdir(store)):
        name = library.rpartition("-")[0]
        if name not in used or library.endswith(".lock") or f"{store}/{library}/" not in rules:
            continue
        for at in ("", "built/", "docs/"):
            path = f"{store}/{library}/{at}"
            for file in sorted(os.listdir(path)) if os.path.isdir(path) else ():
                if re.match(r"(LICEN[CS]E|COPYING|FTL|OFL)", file, re.I) and os.path.isfile(path + file):
                    named[f"{name}_{file}" + ("" if "." in file else ".txt")] = path + file
    for name, path in named.items():
        shutil.copy(path, f"{folder}/{name}")
    return sorted(used - {"nod", "dawn_prebuilt", "sqlite3", "linux_sysroot"} - {name.split("_LIC")[0].split("_COP")[0] for name in named})      # SQLite is in the public domain


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    without = licences(sys.argv[1], sys.argv[2])
    if without:
        print(f"no licence file was found for: {', '.join(without)}")
