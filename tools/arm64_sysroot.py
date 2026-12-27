#!/usr/bin/env python3
"""arm64_sysroot.py FOLDER: puts the files of a Debian 13 for 64-bit ARM there that Jibolba needs to be built and to draw, without root and without
an ARM computer: headers and libraries for cmake/toolchains/linux-arm64-debian.cmake, and Mesa's software renderer for a run under QEMU.
The packages come from Debian's archive of a fixed day and are checked by their SHA-256. 200 MB are downloaded, 1 GB is unpacked; no script of a package runs."""
import hashlib
import io
import lzma
import os
import re
import sys
import tarfile
import urllib.request
from concurrent.futures import ThreadPoolExecutor

DAY = "20261201T000000Z"
ARCHIVE = f"https://snapshot.debian.org/archive/debian/{DAY}"
WANTED = """libc6-dev libstdc++-14-dev libgcc-14-dev linux-libc-dev
    libfreetype-dev libpng-dev libsqlite3-dev libzstd-dev zlib1g-dev
    libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxtst-dev libxkbcommon-dev libx11-xcb-dev
    libwayland-dev libdecor-0-dev libegl-dev libgl-dev libgles-dev libasound2-dev libpulse-dev libpipewire-0.3-dev libudev-dev libdbus-1-dev
    libvulkan1 mesa-vulkan-drivers""".split()
# Programs and data that a package names but a build and a run without a window do not need.
UNWANTED = re.compile(r"^(perl|python3|debconf|dpkg|init-system-helpers|systemd|dbus|gcc-14|cpp-14|binutils|media-types|ucf|adduser|passwd|bash|fonts-|"
                      r"fontconfig-config|xdg-|shared-mime|manpages|iso-codes|session-migration|gsettings|dconf|libgtk|adwaita|hicolor|librsvg|libgdk)")


def get(url, sha256=None):
    for attempt in range(5):
        try:
            with urllib.request.urlopen(url, timeout=120) as answer:
                data = answer.read()
            break
        except OSError as fault:
            if attempt == 4:
                sys.exit(f"arm64_sysroot: {url} cannot be fetched: {fault}. Nothing was unpacked; start again later.")
    if sha256 and hashlib.sha256(data).hexdigest() != sha256:
        sys.exit(f"arm64_sysroot: {url} has another SHA-256 than Debian's list says. Nothing was unpacked.")
    return data


def read_packages():
    packages, provided = {}, {}
    for block in lzma.decompress(get(f"{ARCHIVE}/dists/trixie/main/binary-arm64/Packages.xz")).decode().split("\n\n"):
        fields = dict(line.split(": ", 1) for line in block.splitlines() if ": " in line and line[0] != " ")
        if "Package" in fields:
            packages[fields["Package"]] = fields
            for name in re.findall(r"[\w.+-]+(?= *(?:\(|,|$))", fields.get("Provides", "")):
                provided.setdefault(name, fields["Package"])
    return packages, provided


def choose(packages, provided):
    chosen, open_names = {}, list(WANTED)
    while open_names:
        name = open_names.pop()
        if name in chosen or UNWANTED.match(name):
            continue
        if name not in packages:
            name = provided.get(name)
            if name is None or name in chosen or UNWANTED.match(name):
                continue
        chosen[name] = packages[name]
        for key in ("Pre-Depends", "Depends"):
            for entry in packages[name].get(key, "").split(","):
                first = entry.split("|")[0].strip()         # of alternatives Debian's first choice
                if first:
                    open_names.append(re.match(r"[\w.+-]+", first)[0])
    missing = [name for name in WANTED if name not in chosen and provided.get(name) not in chosen]
    if missing:
        sys.exit(f"arm64_sysroot: Debian's list of {DAY} has no {', '.join(missing)}")
    return chosen


def unpack(deb, folder):
    """A .deb is an ar archive; data.tar.* in it has the files."""
    at = 8
    while at < len(deb):
        name, size = deb[at:at + 16].decode().strip().rstrip("/"), int(deb[at + 48:at + 58])
        at += 60
        if name.startswith("data.tar"):
            with tarfile.open(fileobj=io.BytesIO(deb[at:at + size])) as tar:
                for member in tar:
                    if member.isdev():
                        continue
                    member.mode |= 0o200
                    if member.issym() and member.linkname.startswith("/"):      # must lead into the folder, not into this computer
                        depth = member.name.removeprefix("./").count("/")
                        member.linkname = "../" * depth + member.linkname[1:]
                    tar.extract(member, folder, filter="tar")
            return
        at += size + size % 2
    sys.exit("arm64_sysroot: a package without files")


def main():
    if len(sys.argv) != 2 or sys.argv[1].startswith("-"):
        sys.exit(__doc__)
    folder = os.path.abspath(sys.argv[1])
    if os.path.exists(folder) and os.listdir(folder):
        sys.exit(f"arm64_sysroot: {folder} is not empty. Give another folder, or delete it yourself.")
    chosen = choose(*read_packages())
    print(f"{len(chosen)} packages, {sum(int(p['Size']) for p in chosen.values()) // 1000000} MB", flush=True)
    with ThreadPoolExecutor(4) as pool:
        files = list(pool.map(lambda p: get(f"{ARCHIVE}/{p['Filename']}", p["SHA256"]), chosen.values()))
    # Debian 13 has /lib and /bin as links into /usr
    for name in ("bin", "lib", "sbin"):
        os.makedirs(f"{folder}/usr/{name}")
        os.symlink(f"usr/{name}", f"{folder}/{name}")
    for data in files:
        unpack(data, folder)
    with open(f"{folder}/packages.txt", "w") as f:
        f.writelines(f"{name} {p['Version']}\n" for name, p in sorted(chosen.items()))
    print(f"ready: {folder}")


main()
