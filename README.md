<p align="center"><img src="assets/banner.jpg" alt="Jibolba: a native port of Tak 2: The Staff of Dreams"></p>

# Jibolba

[![Check]][actions] [![Matching]](docs/contributing.md) [![License]](LICENSE)

[Check]: https://github.com/AugusDogus/jibolba/actions/workflows/check.yml/badge.svg
[actions]: https://github.com/AugusDogus/jibolba/actions/workflows/check.yml
[Matching]: https://img.shields.io/badge/game%20source-100%25%20matching-brightgreen
[License]: https://img.shields.io/badge/license-GPL--3.0-blue

A native port of *Tak 2: The Staff of Dreams* (GameCube, 2004), compiled from the game's own source code. No emulator: the C++ that the decompilation [tak2](https://github.com/AugusDogus/tak2) has reconstructed becomes a program of your system, and [Aurora](https://github.com/encounter/aurora) draws in place of the console's graphics chip. Jibolba is a fork of tak2, and every system is a goal.

It has 60 pictures a second, wide screen, high resolutions, better light, and controllers and keyboard, all of it in the game's own Options menu, or the look of 2004 at the press of a key.

> [!IMPORTANT]
> The game itself is not included, and none of its models, textures, sounds or movies. You need your own disc image of the USA version (`G2FE78`), as an `.iso` or `.rvz`.

## What works

The whole game is there: all 44 levels, the Dinky games for two, music, voices, movies and saved games. The levels have been compared with the console's program step by step, but nobody has yet played the port from beginning to end.

- **Linux** (x86-64): can be played
- **macOS**: runs on an Intel Mac, so far in automatic tests only; the program for Apple silicon is built, but has never run
- **Windows**: runs under Wine, also in tests only; nobody has tried it on a real Windows computer yet
- **Phones and consoles**: nothing to play yet. The game's code compiles for Android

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

The game remembers the image; without one it looks beside itself, then asks. Plug in a controller, or use the keyboard: `W` `A` `S` `D` to walk, `Return` to jump, `Backspace` to fight, `Space` for the pause menu. `F9` shows the original look, `F11` fills the screen. [Playing](docs/playing.md) has all keys, the options and where your saved games are.

Known limits:

- Short stops the first time that something new is drawn. They are gone at the next start.
- The hints in the game show the buttons of the GameCube, whatever you hold in your hands.

Next come a game played through to its end, real Windows computers and phones.

## Finding your way

- [The port](docs/port.md): how the game's source runs on other systems, and [how that is checked](docs/checks.md)
- [Where to find what](docs/code_map.md) in the game's source, and [how the game runs](docs/how_the_game_runs.md)
- [Contributing](docs/contributing.md): the same source still builds the `main.dol` of the disc, byte for byte, and has to go on doing so

## Credits

Jibolba has the whole history of [tak2](https://github.com/AugusDogus/tak2), which was rebuilt on the code of [liam02k/tak2](https://github.com/liam02k/tak2). Aurora with [Dawn](https://dawn.googlesource.com/dawn) and [SDL](https://libsdl.org), [FFmpeg](https://ffmpeg.org) and [nod](https://github.com/encounter/nod) do the work of the console. [`THIRD_PARTY.md`](THIRD_PARTY.md) lists everything.

Licensed under the [GPL-3.0](LICENSE); third-party parts keep their own licences. *Tak 2: The Staff of Dreams* belongs to its rights holders, and this project is not affiliated with them.
