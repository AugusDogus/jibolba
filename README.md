# Jibolba

[![License]](LICENSE)

[License]: https://img.shields.io/badge/license-GPL--3.0-blue

A native port of *Tak 2: The Staff of Dreams* (GameCube, 2004): the C++ source of the game, reconstructed by the matching decompilation [tak2](https://github.com/AugusDogus/tak2), compiled for the systems of today. No emulator and no translated machine code. [Aurora](https://github.com/encounter/aurora) takes the place of the console's graphics library.

> [!IMPORTANT]
> **This is not finished.** You can play it on Linux: title, menus, levels, the games for two, pictures, music, voices, movies and saved games are there. All 44 levels run with recorded or random input and are compared with the console's program step by step, but nobody has yet played the whole game through to its end.

> [!IMPORTANT]
> The game itself is not included, and none of its models, textures, sounds or movies. You need your own copy: a disc image of the USA version (`G2FE78`) as an `.iso` or `.rvz`.

## Building

You need clang, CMake 3.24 or newer, [ninja](https://ninja-build.org), Python 3.12 or newer and git. The first configuration downloads Aurora and its libraries. So far this was done on Linux (x86-64); [the port](docs/port.md) says how to build for other systems from there.

```sh
cmake -S . -B build/native/opt -G Ninja
cmake --build build/native/opt
build/native/opt/jibolba                                                   # the game: asks for your disc image, or finds one beside itself
build/native/opt/level_run /path/to/Tak2.iso ST1D1 1500 --input walk 7      # plays a level at random and prints where Tak goes
```

## The console's program

The same source still gives the `main.dol` of the disc, byte for byte. That proves that a change made for the port has not changed the game by accident. It needs [uv](https://docs.astral.sh/uv/getting-started/installation/), and downloads the original compilers:

```sh
uv run tools/setup/check_disc.py /path/to/Tak2.iso
uv run configure.py
uv run ninja            # ends with "build/G2FE78/main.dol: OK"
```

## Finding your way

- [The port](docs/port.md): its folders, tools and checks
- [Where to find what](docs/code_map.md) in the game's source, and [how the game runs](docs/how_the_game_runs.md)
- [Source layout](docs/source_layout.md) and [contributing](docs/contributing.md): headers, names, and how to check a change against the console's program

## Credits

Jibolba is a fork of [tak2](https://github.com/AugusDogus/tak2) and has its whole history. tak2 was rebuilt on the code of [liam02k/tak2](https://github.com/liam02k/tak2), and uses library sources from other decompilations. [`THIRD_PARTY.md`](THIRD_PARTY.md) lists them all.

Licensed under the [GPL-3.0](LICENSE); third-party parts keep their own licences. *Tak 2: The Staff of Dreams* belongs to its rights holders, and this project is not affiliated with them.
