# Aurora in the native build

[Aurora](https://github.com/encounter/aurora) draws. `extern/CMakeLists.txt` names the commit, `patches/aurora-head` has the small changes to it. The first configuration downloads it and its libraries into `~/.cache/jibolba/deps` (`JIBOLBA_DEPS` changes that), where all builds and clones find them; from then on nothing needs the internet. `-DJIBOLBA_AURORA=OFF` builds without it.

`src/sdk/gx_main.h` starts Aurora, with a window or without, and begins, ends and reads pictures. A program with the whole game and Aurora is made by `jibolba_picture_program` in place of `jibolba_program`.

```sh
tests/aurora/check.sh             # an empty picture, then pictures recorded from the reference, drawn and compared
```
