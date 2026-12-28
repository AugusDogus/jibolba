# Building

The [README](../README.md#building) has the short way. In all cases you need [git](https://git-scm.com), [uv](https://docs.astral.sh/uv/getting-started/installation/), which brings CMake and Ninja, and clang. Other compilers do not work: g++ and MSVC evaluate the arguments of a function in another order, and the game depends on it.

The first configuration downloads [Aurora](aurora.md) and its libraries and builds the decoder of the movies. All of that is kept in `~/.cache/jibolba/deps`, and later builds need no internet. `-DJIBOLBA_DEPS=FOLDER` takes another folder.

## Linux

These packages are enough on a new system:

```sh
sudo pacman -S --needed git uv clang make sdl3              # Arch
sudo dnf install git uv clang make SDL3-devel               # Fedora
sudo apt install git curl clang make libsdl3-dev            # Ubuntu 26.04; uv has an installer of its own
```

The build takes the system's SDL 3 if it is there, and it has to be 3.4 or newer. Debian 13 has an older one. Leave `libsdl3-dev` out there, then SDL is built along, with what it needs for windows, sound and controllers:

```sh
sudo apt install git curl clang make libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev \
    libxtst-dev libxkbcommon-dev libwayland-dev libdecor-0-dev libegl-dev libgles-dev libasound2-dev libpulse-dev \
    libpipewire-0.3-dev libudev-dev libdbus-1-dev
```

### One file for other computers

That build runs only on a computer like the one that made it. This one runs on every distribution on x86-64 with glibc 2.28 (2018) or newer and a Vulkan driver:

```sh
uv run tools/package_linux.sh OUT/Jibolba-linux-x86_64.AppImage   # or OUT/FOLDER for the same files in a folder
```

It also needs `lld`, `gcc` for a tool of FFmpeg's build, `strip`, `objdump` and `wayland-scanner`. clang 20 is new enough; `.github/workflows/build-linux.yml` has the packages for Ubuntu 24.04. The first time it downloads the C library of AlmaLinux 8 and the headers of a desktop (`tools/linux_sysroot.py`), and the clang of your computer compiles against those (`cmake/toolchains/linux-x86_64.cmake`). All libraries go into the program but FFmpeg's, which lie beside it. SDL and Dawn load Wayland, X11, the sound and Vulkan from the player's system while the game runs. The script makes nothing if the program needs another library or a newer glibc, or if SDL was built without one of these.

`tools/package_linux.sh OUT build/native/opt` packs a build that is already there, for computers like yours.

## macOS

macOS 13 or newer, with Xcode. The target `app` makes `Jibolba.app`:

```sh
uv run cmake -S . -B build/native/opt -G Ninja
uv run cmake --build build/native/opt --target app
open build/native/opt/Jibolba.app
```

This app is for the processor of the Mac that built it. The one for all others, with Apple's and with Intel's processors, is made by

```sh
uv run tools/package_macos.sh OUT
```

`OUT/Jibolba-macos-universal.zip` has the app, built twice and joined. The script makes nothing if a program or library in it needs something that is neither in the app nor part of macOS, or a newer macOS than 13. The signature has no name in it, so macOS [asks](playing.md#macos-asks-before-the-first-start) before the first start.

## Windows

The program for Windows is built on Linux, with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (tried: 20261215). A build on Windows itself has not been tried. `.github/workflows/build-windows.yml` has all the steps for a new Ubuntu 24.04.

```sh
sudo apt install curl gcc git libc6-dev make python3 xz-utils        # Ubuntu; uv has an installer of its own
export LLVM_MINGW=/path/to/llvm-mingw
uv run tools/cross windows-x86_64
uv run tools/package_windows.py OUT
```

`OUT/Jibolba` is then a folder that starts by a double click on Windows 10 (version 1903) or newer, `OUT/Jibolba-windows-x86_64.zip` the same as an archive. The first build takes much longer than the others, because Dawn, Aurora's graphics library, is built from its sources.

## Other systems

`tools/cross` also builds for Linux on ARM, and compiles the game for macOS and Android; `cmake/toolchains` says what each one needs. `tools/arm64_sysroot.py FOLDER` fetches what a build with pictures for 64-bit ARM needs of Debian; then `ARM64_SYSROOT=FOLDER tools/cross linux-arm64-debian` builds it.

A new system needs a file `src/shell/start/platform_NAME.cpp`, a graphics interface that [Dawn](https://dawn.googlesource.com/dawn) knows, and SDL 3. Nothing in the game's source should have to change.

## Releases

GitHub makes them (`.github/workflows/release.yml`), with the scripts above and without a disc image:

1. Put the new version into `VERSION`, and correct `.github/release-notes.md` if something in it has changed.
2. Bring both to `main` and start the workflow *release* there with *publish*. It makes the tag, `v` and the version. Or push that tag yourself.

Only if the checks, the three packages and their tests are all good, they are published together with `SHA256SUMS`. Without *publish* the same run only builds and tests; the packages are then in its artifacts for a week. `build-linux`, `build-windows` and `build-macos` can also be started alone.

## Options

| Option of CMake | |
|---|---|
| `JIBOLBA_SANITIZE=ON` | with AddressSanitizer and UndefinedBehaviorSanitizer, for tests; `memory` and `strict` are two more kinds |
| `JIBOLBA_MOVIES=system` | the FFmpeg of the system in place of our own small build of it; `OFF`: no movies |
| `JIBOLBA_NOD=OFF` | without packed disc images (`.rvz`) |
| `JIBOLBA_AURORA=OFF` | without pictures: only the programs for tests |
| `JIBOLBA_FAST_AURORA=ON` | Aurora with [two changes](aurora.md#what-could-be-offered-to-aurora) that save work and the stops of a first start |
| `AURORA_DIR=FOLDER` | your own checkout of Aurora |

## The console's program

The same source also gives the `main.dol` of the disc, byte for byte. That needs no clang; uv and the build download the original compilers. [Dependencies](dependencies.md) has the details for each system.

```sh
uv run tools/setup/check_disc.py /path/to/Tak2.iso
uv run configure.py
uv run ninja
```

It ends with `build/G2FE78/main.dol: OK`.
