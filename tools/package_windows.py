#!/usr/bin/env python3
"""package_windows.py OUT [BUILD]: puts together the folder that a player unpacks and starts by a double click: OUT/Jibolba and OUT/Jibolba-windows-x86_64.zip.
BUILD (default build/native/windows-x86_64) is a finished build. Every DLL that the program needs must be one of Windows 10 or lie in BUILD, or nothing is made.
The disc image is not in it. LLVM_MINGW: as for the build. build/native/windows-x86_64/jibolba.exe keeps the names for the addresses in a player's log."""
import os
import re
import shutil
import subprocess
import sys
import zipfile

ROOT = os.path.realpath(os.path.join(os.path.dirname(os.path.realpath(__file__)), ".."))
# What Windows 10 brings itself. A name that is not here is a DLL that a player might not have.
WINDOWS = re.compile(r"^(api-ms-win-(core|crt)-.*|advapi32|bcrypt|bcryptprimitives|cfgmgr32|combase|crypt32|d3d11|d3d12|d3dcompiler_47|dbghelp|dwmapi|dxgi|gdi32|hid|imm32|"
                     r"kernel32|kernelbase|msvcrt|ntdll|ole32|oleaut32|rpcrt4|secur32|setupapi|shcore|shell32|shlwapi|ucrtbase|user32|userenv|uxtheme|version|winmm|ws2_32)\.dll$", re.I)
README = """Jibolba

The game itself is not included. You need your own disc image of the USA version of "Tak 2: The Staff of Dreams" (GameCube, G2FE78), as .iso or .rvz.

Unpack the whole folder, put the image into it if you like, and double-click jibolba.exe. Without an image beside it the game asks for one, once.
It needs Windows 10 (version 1903) or newer, 64 bits, and a graphics card with a driver for Direct3D 12, Direct3D 11 or Vulkan.

Windows may warn you about a program from an unknown publisher, because this one is not signed.

Settings and saved games:  %APPDATA%\\Jibolba
Log and cache:             %LOCALAPPDATA%\\Jibolba

Free software under the GNU General Public License 3.0. The folder "licences" has its text and those of the parts of others.
Tak 2: The Staff of Dreams belongs to its rights holders. This project is not affiliated with them.
"""


def imports(file):
    text = subprocess.run([f"{os.environ['LLVM_MINGW']}/bin/llvm-readobj", "--coff-imports", file], check=True, capture_output=True, text=True).stdout
    return re.findall(r"^  Name: (\S+)", text, re.M)


def needed(build):
    """The DLLs of the build that the program and they themselves need."""
    found, open_files, missing = [], ["jibolba.exe"], []
    beside = {name.lower(): name for name in os.listdir(build) if name.lower().endswith(".dll")}
    while open_files:
        file = open_files.pop()
        for name in imports(f"{build}/{file}"):
            own = beside.get(name.lower())
            if own and own not in found:
                found.append(own)
                open_files.append(own)
            elif not own and not WINDOWS.match(name):
                missing.append(f"{file} needs {name}")
    if missing:
        sys.exit("package_windows: these DLLs are neither in the build nor a part of Windows, and nothing was made:\n  " + "\n  ".join(missing))
    return sorted(found)


def licences(build, folder):
    """The licence files of everything that the build has taken from the store of the libraries."""
    shutil.copy(f"{ROOT}/LICENSE", f"{folder}/LICENSE.txt")
    shutil.copy(f"{ROOT}/THIRD_PARTY.md", f"{folder}/THIRD_PARTY.md")
    shutil.copy(f"{ROOT}/src/shell/start/licence_nod.txt", f"{folder}/nod_LICENSE.txt")      # its archive has none
    store = re.search(r"^JIBOLBA_DEPS:\w+=(.*)$", open(f"{build}/CMakeCache.txt").read(), re.M)[1]
    used = set(re.findall(re.escape(store) + r"/([\w.+-]+)-[0-9a-f]{10}/", open(f"{build}/build.ninja").read()))
    named = {}
    for library in sorted(os.listdir(store)):
        name = library.rpartition("-")[0]
        if name not in used or library.endswith(".lock") or f"{store}/{library}/" not in open(f"{build}/build.ninja").read():
            continue
        for at in ("", "built/", "docs/"):
            path = f"{store}/{library}/{at}"
            for file in sorted(os.listdir(path)) if os.path.isdir(path) else ():
                if re.match(r"(LICEN[CS]E|COPYING|FTL|OFL)", file, re.I) and os.path.isfile(path + file):
                    named[f"{name}_{file}" + ("" if "." in file else ".txt")] = path + file
    for name, path in named.items():
        shutil.copy(path, f"{folder}/{name}")
    return sorted(used - {"nod", "sqlite3"} - {name.split("_LIC")[0].split("_COP")[0] for name in named})      # SQLite is in the public domain


def main():
    if len(sys.argv) not in (2, 3) or sys.argv[1].startswith("-") or "LLVM_MINGW" not in os.environ:
        sys.exit(__doc__)
    out, build = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else ROOT + "/build/native/windows-x86_64")
    if not os.path.exists(f"{build}/jibolba.exe"):
        sys.exit(f"package_windows: there is no jibolba.exe in {build}. Build it with tools/cross windows-x86_64.")
    if not os.path.exists(f"{build}/initial_pipeline_cache.db"):
        sys.exit(f"package_windows: there is no initial_pipeline_cache.db in {build}, without it the first start stops again and again. Build with -DJIBOLBA_PIPELINES=ON.")
    dlls = needed(build)
    folder = f"{out}/Jibolba"
    if os.path.exists(folder):
        sys.exit(f"package_windows: {folder} is there already; delete it or name another place. A player's disc image may lie in it.")
    os.makedirs(f"{folder}/licences")
    subprocess.run([f"{os.environ['LLVM_MINGW']}/bin/llvm-strip", "-o", f"{folder}/jibolba.exe", f"{build}/jibolba.exe"], check=True)
    for name in [*dlls, "initial_pipeline_cache.db"]:
        shutil.copy(f"{build}/{name}", folder)
    with open(f"{folder}/README.txt", "w", newline="\r\n") as f:
        f.write(README)
    without = licences(build, f"{folder}/licences")
    archive = f"{out}/Jibolba-windows-x86_64.zip"
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for path, _, files in os.walk(folder):
            for name in sorted(files):
                z.write(f"{path}/{name}", os.path.relpath(f"{path}/{name}", out))
    print(f"{folder}: jibolba.exe, {', '.join(dlls) or 'no DLL'}; {os.path.getsize(archive) / 1e6:.0f} MB packed")
    if without:
        print(f"no licence file was found for: {', '.join(without)}")


main()
