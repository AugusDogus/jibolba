<p align="center"><img src="assets/banner.jpg" alt="Jibolba: a native port of Tak 2: The Staff of Dreams"></p>

# Jibolba

[![Release]][latest] [![Check]][actions] [![Matching]](docs/contributing.md) [![License]](LICENSE)

[Release]: https://img.shields.io/github/v/release/AugusDogus/jibolba?label=download
[latest]: https://github.com/AugusDogus/jibolba/releases/latest
[Check]: https://github.com/AugusDogus/jibolba/actions/workflows/check.yml/badge.svg
[actions]: https://github.com/AugusDogus/jibolba/actions/workflows/check.yml
[Matching]: https://img.shields.io/badge/game%20source-100%25%20matching-brightgreen
[License]: https://img.shields.io/badge/license-GPL--3.0-blue

A native port of *Tak 2: The Staff of Dreams* (GameCube, 2004), compiled from the game's own source code. No emulator: the C++ that the decompilation [tak2](https://github.com/AugusDogus/tak2) has reconstructed becomes a program of your system, and [Aurora](https://github.com/encounter/aurora) draws in place of the console's graphics chip. Jibolba is a fork of tak2, and every system is a goal.

It has 60 pictures a second, wide screen, high resolutions, better light, keyboard and mouse or controllers, all of it in the game's own Options menu, or the look of 2004 at the press of a key.

Turn on **Options → Look → Remaster** for [new scenery, smoother characters, ray-traced sunlight and water reflections](docs/remaster.md). Press `F9` to compare with the original look.

> [!IMPORTANT]
> The game itself is not included, and none of its models, textures, sounds or movies. You need your own disc image of the USA version (`G2FE78`), as an `.iso` or `.rvz`.

## Original vs. Remaster

https://github.com/user-attachments/assets/fcbe25d7-b0bc-4f00-8af2-88f364d84167

The same gameplay at 480p and 1080p (2:25). [Download the full-quality video (441 MB)](https://github.com/AugusDogus/jibolba/releases/download/v0.2.0/Jibolba-Original-vs-Remaster.mp4)

## Download

| System | File | Start |
|---|---|---|
| Windows 10 or newer | [Jibolba-windows-x86_64.zip](https://github.com/AugusDogus/jibolba/releases/latest/download/Jibolba-windows-x86_64.zip) | Unpack the whole folder and start `jibolba.exe`. Windows warns, because the program is not signed: *More info*, *Run anyway* |
| macOS 13 or newer | [Jibolba-macos-universal.zip](https://github.com/AugusDogus/jibolba/releases/latest/download/Jibolba-macos-universal.zip) | Unpack it, move `Jibolba.app` to *Applications* and open it. It is signed for no Apple account and not notarized, so macOS refuses at first. Then go to *System Settings*, *Privacy & Security*, click *Open Anyway* and enter your password ([older versions](docs/playing.md#macos-asks-before-the-first-start)) |
| Linux on x86-64 | [Jibolba-linux-x86_64.AppImage](https://github.com/AugusDogus/jibolba/releases/latest/download/Jibolba-linux-x86_64.AppImage) | `chmod +x Jibolba-linux-x86_64.AppImage`, then start it. With `--add-to-menu` it puts itself into your launcher. It needs glibc 2.28 (2018) and a driver for Vulkan |

Put your disc image beside the program, or pick it in the window that opens.

## What works

The whole game is there: all 44 levels, the Dinky games for two, music, voices, movies and saved games. Automatic tests have compared the levels with the console's program step by step. **But nobody has played further by hand than into the fifth level, and 14 of the later levels and the Dinky games have only been played with random input.** So save often, and [report](https://github.com/AugusDogus/jibolba/issues) what breaks.

- **Linux**: played by the automatic tests, with pictures and sound; the first four levels and the beginning of the fifth also by hand, with keyboard and mouse
- **Windows**: the same tests under Wine; nobody has played it on a real Windows computer yet
- **macOS**: the same tests on an Intel Mac; on Apple silicon it has never run with a disc image
- **Controllers**: tested with imitated ones only, not with real ones
- **Phones and consoles**: nothing to play yet. The game's code compiles for Android

In the first minutes there can be short stops, or something appears a moment late the first time you see it. That is gone at the next start.

## Building

You need [git](https://git-scm.com), [uv](https://docs.astral.sh/uv/getting-started/installation/) and clang; on Linux also [some packages](docs/building.md#linux). uv and the build download everything else.

```sh
git clone https://github.com/AugusDogus/jibolba.git
cd jibolba
uv run cmake -S . -B build/native/opt -G Ninja
uv run cmake --build build/native/opt --target jibolba
```

The first time takes a few minutes. [Building](docs/building.md) has macOS, Windows and all options.

## Playing

```sh
build/native/opt/jibolba /path/to/Tak2.iso
```

The game remembers the image. Walk with `W` `A` `S` `D`, look around with the mouse, jump with `Space`, attack with the left mouse button, throw with the right one, and use things with `E`, or plug in a controller. `Escape` pauses. `F9` shows the original look, `F11` fills the screen. [Playing](docs/playing.md) has all controls, the options and where your saved games are.

## Finding your way

- [The port](docs/port.md): how the game's source runs on other systems, and [how that is checked](docs/checks.md)
- [Where to find what](docs/code_map.md) in the game's source, and [how the game runs](docs/how_the_game_runs.md)
- [Contributing](docs/contributing.md): the same source still builds the `main.dol` of the disc, byte for byte, and has to go on doing so

## Credits

Jibolba starts from [tak2](https://github.com/AugusDogus/tak2), which was rebuilt on the code of [liam02k/tak2](https://github.com/liam02k/tak2) and has the history of the game's source. Aurora with [Dawn](https://dawn.googlesource.com/dawn) and [SDL](https://libsdl.org), [FFmpeg](https://ffmpeg.org) and [nod](https://github.com/encounter/nod) do the work of the console. [`THIRD_PARTY.md`](THIRD_PARTY.md) lists everything.

Licensed under the [GPL-3.0](LICENSE); third-party parts keep their own licences. *Tak 2: The Staff of Dreams* belongs to its rights holders, and this project is not affiliated with them.
