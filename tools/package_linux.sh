#!/bin/bash
# package_linux.sh OUT.AppImage          one file for players: it runs on every Linux on x86-64 with glibc 2.28 (2018) or newer. Builds the program for that first,
#                                        in build/native/linux-x86_64 (cmake/toolchains/linux-x86_64.cmake). Needs lld and wayland-scanner; the first time also the
#                                        internet, for the headers of the older system and the tools for the file (100 MB, kept with the other libraries)
# package_linux.sh FOLDER                the same files in a folder, which is made anew; it is started by its AppRun
# package_linux.sh FOLDER|OUT.AppImage BUILD   packs this finished build. One of build/native/opt uses libraries of this computer, and runs only on one like it
# JOBS: default 4. Nothing of the disc is in it. build/native/linux-x86_64/jibolba keeps the names for the addresses in a player's log.
set -eu
R=$(cd "$(dirname "$0")/.." && pwd); [ $# -ge 1 ] && [ "${1#-}" = "$1" ] || { sed -n '2,7s/^# //p' "$0"; exit 2; }
O=$(realpath -m "$1") B=${2:-$R/build/native/linux-x86_64}
fail() { echo "package_linux: $*" >&2; exit 1; }
[ ! -d "$O" ] || [ -x "$O/jibolba" ] || fail "$O is there and is not such a folder; nothing was changed"
STORE=${JIBOLBA_DEPS:-${XDG_CACHE_HOME:-$HOME/.cache}/jibolba/deps}; mkdir -p "$STORE" "$(dirname "$O")" "$(dirname "$B")"

# fetch NAME URL SHA256: the file $STORE/NAME
fetch() {
    [ -f "$STORE/$1" ] || { curl -fsSL -o "$STORE/$1.$$" "$2" || { rm -f "$STORE/$1.$$"; fail "$2 could not be fetched"; }; mv "$STORE/$1.$$" "$STORE/$1"; }
    echo "$3  $STORE/$1" | sha256sum -c --quiet - || fail "$STORE/$1 is not the file that this script knows. Delete it and try again."
}

if [ $# -lt 2 ]; then
    export LINUX_SYSROOT=$STORE/linux_sysroot-$(sha256sum "$R/tools/linux_sysroot.py" | cut -c1-10)
    [ -d "$LINUX_SYSROOT" ] || "$R/tools/linux_sysroot.py" "$LINUX_SYSROOT"
    cmake -S "$R" -B "$B" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$R/cmake/toolchains/linux-x86_64.cmake" > "$B.log" 2>&1 || { tail -20 "$B.log"; fail "the build could not be configured, see $B.log"; }
    cmake --build "$B" -j "${JOBS:-4}" --target jibolba >> "$B.log" 2>&1 || { grep -E 'error|FAILED' -A3 "$B.log" | head -30; fail "the build failed, see $B.log"; }
    # SDL leaves out what it does not find, without an error. These are the ways to the screen, the speakers and the controllers.
    for part in VIDEO_DRIVER_WAYLAND_DYNAMIC VIDEO_DRIVER_X11_DYNAMIC VIDEO_VULKAN AUDIO_DRIVER_PIPEWIRE_DYNAMIC AUDIO_DRIVER_PULSEAUDIO_DYNAMIC AUDIO_DRIVER_ALSA_DYNAMIC UDEV_DYNAMIC; do
        grep -rqs "^#define SDL_$part" "$B"/_deps/sdl-build/include* || fail "SDL was built without $part, see $B.log"
    done
fi
[ -x "$B/jibolba" ] || fail "$B/jibolba is missing: cmake --build $B"
[ -e "$B/initial_pipeline_cache.db" ] || fail "$B/initial_pipeline_cache.db is missing, without it the first start stops again and again: build with -DJIBOLBA_PIPELINES=ON"
! grep -q '^JIBOLBA_PRIVATE_DESKTOP:.*=ON' "$B/CMakeCache.txt" || echo "package_linux: local.cmake is set for unattended tests, so this one finds no display and no speakers. Make one for a player in a fresh clone."

T=$(mktemp -d "$(dirname "$O")/.package.XXXXXX"); trap 'rm -rf "$T"' EXIT; A=$T/app; mkdir -p "$A/licences"
cp "$B/jibolba" "$B/initial_pipeline_cache.db" "$R/assets/linux/AppRun" "$R/assets/linux/jibolba.desktop" "$A/"; strip --strip-debug "$A/jibolba"
cp "$R/assets/icon.png" "$A/jibolba.png"; ln -s jibolba.png "$A/.DirIcon"
# The sizes for the menu of a desktop (assets/linux/AppRun), out of the finished pictures, because neither builders nor players need ImageMagick
python3 - "$R/assets" "$A/usr/share/icons/hicolor" <<'END'
import os, struct, sys
assets, out = sys.argv[1:]
ico, pictures = open(f"{assets}/icon.ico", "rb").read(), {512: open(f"{assets}/icon.png", "rb").read()}
for i in range(struct.unpack_from("<H", ico, 4)[0]):
    width, length, at = struct.unpack_from("<B7x2I", ico, 6 + 16 * i)
    pictures[width or 256] = ico[at:at + length]
for size in 16, 24, 32, 48, 64, 128, 256, 512:
    os.makedirs(f"{out}/{size}x{size}/apps")
    with open(f"{out}/{size}x{size}/apps/jibolba.png", "wb") as f:
        f.write(pictures[size])
END
"$R/tools/package_licences.py" "$B" "$A/licences"
[ "${O%.AppImage}" = "$O" ] || cp "$R/assets/linux/licence_uruntime.txt" "$A/licences/uruntime_LICENSE.txt"
# FFmpeg's libraries for the movies stay replaceable (LGPL), so they lie beside the program under the names it looks for
needs() { readelf -d "$@" | sed -n 's/.*NEEDED.*\[\(.*\)\]/\1/p' | sort -u; }
for name in $(needs "$B/jibolba" | grep '^libav'); do cp -L "$(ldd "$B/jibolba" | awk -v n="$name" '$1 == n { print $3 }')" "$A/$name"; done

# Beside the C library nothing may be asked of the player's system
others=$(needs "$A"/jibolba "$A"/lib* | grep -vxE 'lib(c|m|dl|rt|pthread)\.so\.[0-9]+|ld-linux-x86-64\.so\.2' | while read -r name; do [ -e "$A/$name" ] || echo "$name"; done)
glibc=$(objdump -T "$A"/jibolba "$A"/lib* | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)
if [ $# -lt 2 ]; then
    [ -z "$others" ] || fail "the program needs libraries that others may not have: $(echo $others)"
    [ "$(printf '%s\n' "$glibc" GLIBC_2.28 | sort -V | tail -1)" = GLIBC_2.28 ] || fail "the program needs $glibc, which is newer than 2.28: $(objdump -T "$A"/jibolba "$A"/lib* | grep -F "$glibc" | awk '{print $NF}' | sort -u | head -5 | tr '\n' ' ')"
    shown=$(objdump -T "$A/jibolba" | awk '/ g | w / && !/UND/ { print $NF }')
    [ -z "$shown" ] || fail "the libraries of the player's system would take these names of the program for their own: $(echo $shown)"
elif [ -n "$others" ]; then echo "package_linux: only for this computer or one like it, because it uses $(echo $others)"; fi

if [ "${O%.AppImage}" = "$O" ]; then rm -rf "$O"; mv "$A" "$O"
else
    # The beginning of the file, which mounts the rest and starts it. Unlike AppImage's own it also works without FUSE: it then unpacks the files for the time of the run.
    fetch uruntime-0.8.5 https://github.com/VHSgunzo/uruntime/releases/download/v0.8.5/uruntime-appimage-squashfs-lite-x86_64 95fcae18298788ee08e8fc29c4e33ac85dcd2b01fb631dda33d60b8ab8e5b4a5
    if ! pack=$(command -v mksquashfs); then
        fetch appimagetool-1.9.1 https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
        cp "$STORE/appimagetool-1.9.1" "$T/tool"; chmod +x "$T/tool"; (cd "$T" && ./tool --appimage-extract usr/bin/mksquashfs > /dev/null); pack=$T/squashfs-root/usr/bin/mksquashfs
    fi
    "$pack" "$A" "$T/files" -comp zstd -Xcompression-level 19 -all-root -noappend -no-progress -quiet > /dev/null
    cat "$STORE/uruntime-0.8.5" "$T/files" > "$T/image"; chmod 755 "$T/image"; mv "$T/image" "$O"
fi
echo "$O: $(du -shL "$O" | cut -f1), needs $glibc or newer; $(needs "$B/jibolba" | grep -c '^libav') libraries beside the program"
