# Aurora in the port

[Aurora](https://github.com/encounter/aurora) draws. `extern/CMakeLists.txt` names the commit. Its sources are used as they are; [docs/aurora.md](../docs/aurora.md) says what the build arranges around them. The first configuration downloads it and its libraries into `~/.cache/jibolba/deps` (`JIBOLBA_DEPS` changes that), where all builds and clones find them; from then on nothing needs the internet. `-DJIBOLBA_AURORA=OFF` builds without it.

`src/sdk/gx_main.h` starts Aurora, with a window or without, and begins, ends and reads pictures. A program with the whole game and Aurora is made by `jibolba_picture_program` in place of `jibolba_program`.

```sh
tests/aurora/check.sh             # an empty picture, then pictures recorded from the reference, drawn and compared
```

`pipelines.txt` lists what Aurora has to compile for the game, so that the first start does not stop for it: [the first start](../docs/aurora.md#the-first-start). The build makes `initial_pipeline_cache.db` of it, which belongs beside the program. `-DJIBOLBA_PIPELINES=OFF` leaves it out.

For Windows Aurora is built with llvm-mingw like the rest, and all libraries go into the program (`extern/windows.cmake`). Dawn is offered for MSVC only, so it is built here from its sources, once for each computer, which took half an hour on a busy one. `patches/dawn` has the few lines that mingw needs, `extern/windows` the headers that it lacks. Direct3D 12 and 11 compile their shaders with the `d3dcompiler_47.dll` of Windows; Microsoft's newer compiler (`dxcompiler.dll`, `dxil.dll`) would be used if a player put both beside the program, but its licence does not fit into this one.

Under Wine `BUILD=build/native/windows-x86_64 tests/aurora/places.py ST1D1` compares pictures with the reference. Without a display Wine offers Vulkan only.

Rules that this test found:

- GX functions may only be called between `gx_main::BeginPicture` and `EndPicture`. That holds for the start of the engine, too: `gfxInitVideo` waits in `GXDrawDone`, and a viewport outside of a picture ends the program.
- Aurora's own GX functions put other offsets into the registers of the viewport and the scissor than the console's library. So these registers may only be set through the functions, never by a list from the console.
- A copy to the screen only clears if `AuroraConfig.emulateXfb` is on (`Settings::screen_copies`). The console's program clears by such copies up to four times in a picture; on the host `Gx__Clear` does it without a copy, and the setting is off.
- The reference draws with multisampling in a window; `--msaa 1 --aniso 0` makes its pictures equal to the last bit.
