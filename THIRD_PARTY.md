# Third-party components

This project's own files are licensed under the GNU General Public License v3.0 (see `LICENSE`). The components below keep their own
licenses; the GPL-3.0 is compatible with each license named here.

The source of every release is at https://github.com/AugusDogus/jibolba, under the tag of its version.

## The game's source and the console's program

| Component | Where | License |
|---|---|---|
| [tak2](https://github.com/AugusDogus/tak2), the matching decompilation of the game, of which this repository is a fork | repository; its history until commit 10e9a277 is there | GNU GPL 3.0 (`LICENSE`) |
| [liam02k/tak2](https://github.com/liam02k/tak2), on whose code the present source was started in December 2026 (the project itself began in March 2026) | repository | GNU GPL 3.0 (`LICENSE`) |
| Banner of the README, `assets/banner.jpg` | assets/ | **not under this project's licence**: the picture is from the game's intro movie, lettering and font are from the game. They belong to its rights holders |
| Icon, `assets/icon.png`, `icon.ico` and `icon.icns` | assets/, and in the packages | **not under this project's licence**: a picture from the game's intro movie, which belongs to its rights holders |
| decomp-toolkit project template (`configure.py`, `tools/project.py`, `tools/download_tool.py`, `tools/decompctx.py`, `tools/changes_fmt.py`, `tools/transform_dep.py`, `docs/{dependencies,symbols,splits}.md`) | repository | CC0 1.0 (https://github.com/encounter/dtk-template) |
| `tools/ninja_syntax.py` | tools/ | Apache License 2.0 (Google Inc., from the Ninja project) |
| zlib 1.1.4 sources | `src/zlib/` | zlib license (Jean-loup Gailly and Mark Adler), see the headers |
| Nintendo's Dolphin SDK, decompiled | `include/sdk/`, `src/dolphin/` | mostly from [doldecomp/dolsdk2004](https://github.com/doldecomp/dolsdk2004), which states **no licence**; parts from [projectPiki/pikmin2](https://github.com/projectPiki/pikmin2), [doldecomp/mkdd](https://github.com/doldecomp/mkdd), [bfbbdecomp/bfbb](https://github.com/bfbbdecomp/bfbb), [karamzov123/fzero-gx-decomp](https://github.com/karamzov123/fzero-gx-decomp), [mitsevox/mvp2005](https://github.com/mitsevox/mvp2005) and [dbalatoni13/nfsmw](https://github.com/dbalatoni13/nfsmw) (the VM library), all CC0 1.0. The SDK itself is Nintendo's; each file in `src/dolphin/` names its origin |
| CodeWarrior runtime helpers | `src/Runtime/` | from [projectPiki/pikmin2](https://github.com/projectPiki/pikmin2) (CC0 1.0) |
| newlib 1.8.2 | `src/libc/`, `src/libm/`, `include/newlib/` | BSD-style licences, see `include/newlib/COPYING.NEWLIB` and `src/libc/strtod2.license.terms`. SN Systems' changes to it follow [emoose/re4](https://github.com/emoose/re4) (CC0 1.0) |
| GCC support library and headers | `src/libgcc/`, `va-ppc.h` parts of `include/newlib/` and `src/libc/` | GNU GPL 2.0 or later (GCC 2.95.3, EGCS 1.1.2), `libgcc2.c` with its linking exception |
| SN Systems' runtime (libsn), decompiled | `src/libsn/` | from [emoose/re4](https://github.com/emoose/re4) and [dbalatoni13/nfsmw](https://github.com/dbalatoni13/nfsmw) (CC0 1.0); `malloc.c`, `builtin-delete.c` and `tors.c` written for this project |
| Bink video, decompiled | `src/bink/`, `include/bink/` | from [mitsevox/n100f](https://github.com/mitsevox/n100f) (CC0 1.0). Contains Takuya Ooura's FFT package and parts of the Independent JPEG Group's software (`src/bink/src/sdk/IJG-README`) |
| Hash function lookup2 | in `src/game/math/hash.cpp` | public domain (Bob Jenkins) |
| XML reader | `src/xml/` | written for this project, partly after [thebabyhippo303/dbzsagas-decomp](https://github.com/thebabyhippo303/dbzsagas-decomp) (CC0 1.0) |
| Build tools downloaded by `configure.py` (decomp-toolkit, objdiff, wibo, binutils, compilers) | `build/` | their own licenses; the SN ProDG and Metrowerks compilers are proprietary and fetched from the usual decomp mirrors, not redistributed here |

## The port

| Component | Where | License |
|---|---|---|
| [liam02k/tak2](https://github.com/liam02k/tak2), the macOS port from which the older, translated app grew | `tests/functions/interpreter/`, the interpreter of that app; `src/sdk/dtk.cpp` and the music in `src/sdk/ai.cpp`, rewritten after its `dtk.h`; `src/shell/sound_queue.cpp`, after its `AudioRing`; `src/sdk/ax_mixer.cpp`, after its `ax_dsp.cpp`. `reference/reference.patch` and `tests/aurora/recorder.patch` change files of the app, which are not in this repository | GNU GPL 3.0 (`LICENSE`) |
| Nintendo's sound libraries AX, MIX and AXFX | none of their code is in the port: `src/sdk/ax.cpp`, `mix.cpp` and `axfx.cpp` are written anew, with the behaviour and the constants that `src/dolphin/ax`, `mix` and `axfx` show | GNU GPL 3.0 (`LICENSE`) for the new files |
| the same older app, `runtime/src/look.cpp` | `src/sdk/gx_look.cpp`, rewritten after it; the formula of the highlights in `src/sdk/gx_lighting.cpp` | GNU GPL 3.0 (`LICENSE`) |
| newlib 1.8.2, maths functions by SunPro | `src/clib/console_math.cpp`, rewritten after them | permissive notice of Sun Microsystems, in the file |
| Tcl 8.4.0, `compat/strtod.c` | `Game__Atof` in `src/clib/console_text.cpp`, rewritten after it | Tcl licence, BSD-style: `src/clib/licence_tcl.txt` |
| [emoose/re4](https://github.com/emoose/re4), `src/game/vfprintf.c` | `FormatFloat` in `src/clib/console_text.cpp`, rewritten after it | CC0 1.0 |
| [minicoro](https://github.com/edubart/minicoro), commit 02dad0f8 | `src/third_party/minicoro.h`, unchanged | public domain / MIT No Attribution (Eduardo Bart) |
| [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN), the network `realesr-animevideov3` for four times the size | `src/options/enlarger/animevideov3_x4.f16`: its numbers from `realesr-animevideov3-x4.bin` of release v0.2.5.0, all with 16 bits and without the headers of the layers; in the program. `enlarger.cpp`, which calculates with them, is written for this project | BSD 3-Clause (Xintao Wang): `src/options/enlarger/licence_realesrgan.txt` |
| [Aurora](https://github.com/encounter/aurora) | downloaded by CMake (`extern/CMakeLists.txt` names the commit), used without changes; `docs/aurora/*.patch` are proposals for it and quote lines of it | MIT (Luke Street) |
| [nod](https://github.com/encounter/nod) v2.0.0-alpha.12, with the Rust libraries in it | built by its author, downloaded by CMake (`src/shell/start/start.cmake`); linked into the player's program, reads packed disc images | MIT or Apache License 2.0 (Luke Street). The libraries in it have permissive licences. All of them: `src/shell/start/licence_nod.txt` |
| [Dawn](https://dawn.googlesource.com/dawn) (WebGPU) | downloaded by Aurora's CMake; for Windows built from its sources (`extern/build_dawn.sh`) with `patches/dawn/0001-mingw.patch`, together with Abseil, SPIRV-Tools and SPIRV-Headers (Apache License 2.0, MIT) and the Vulkan headers (Apache License 2.0) | BSD 3-Clause (The Dawn & Tint Authors) |
| [Abseil](https://github.com/abseil/abseil-cpp) | the same | Apache License 2.0 (Google Inc.) |
| [{fmt}](https://github.com/fmtlib/fmt) | the same | MIT (Victor Zverovich and contributors) |
| [Dear ImGui](https://github.com/ocornut/imgui) | the same | MIT (Omar Cornut) |
| [nlohmann/json](https://github.com/nlohmann/json) | the same | MIT (Niels Lohmann) |
| [Tracy](https://github.com/wolfpld/tracy), switched off | the same | BSD 3-Clause (Bartosz Taudul) |
| [xxHash](https://github.com/Cyan4973/xxHash) | the same | BSD 2-Clause (Yann Collet) |
| [FFmpeg](https://ffmpeg.org) 9.0.3, libavcodec and libavutil with the Bink decoders only | downloaded and built by CMake (`extern/movies.cmake`, `extern/build_ffmpeg.sh`), unchanged; shared libraries beside the program | GNU LGPL 2.1 or later (the FFmpeg developers): no part under the GPL is switched on. Who gives the program away gives FFmpeg's sources or their address with it, and leaves the libraries replaceable |
| [SDL 3](https://libsdl.org) | the system's, or downloaded by Aurora's CMake | zlib license (Sam Lantinga and contributors) |
| FreeType, libpng, SQLite, zstd, zlib | the system's, or downloaded by Aurora's CMake (zlib-ng for zlib) | their own licenses: FreeType License or GPL 2.0; libpng license; public domain; BSD 3-Clause or GPL 2.0; zlib license |
| GCC's C++ library 13 and support library | in the program for Linux that `tools/package_linux.sh` makes; `tools/linux_sysroot.py` fetches them from AlmaLinux, together with headers of glibc and of the desktop's libraries, which are only used to build | GNU GPL 3.0 with the GCC Runtime Library Exception |
| [mingw-w64](https://www.mingw-w64.org) with winpthreads, and LLVM's libc++, libunwind and compiler-rt | in the program for Windows and its DLLs; they come with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) | permissive notices of the mingw-w64 project and others; Apache License 2.0 with LLVM Exceptions. `tools/package_windows.py` puts them into the package |
| [uruntime](https://github.com/VHSgunzo/uruntime) 0.8.5 | downloaded by `tools/package_linux.sh`, unchanged; the beginning of the AppImage, a program of its own that mounts or unpacks the rest and starts it | MIT (VHSgunzo). In it are squashfuse (BSD 2-Clause), libfuse (GNU LGPL 2.1), squashfs-tools (GNU GPL 2.0 or later) and zstd (BSD 3-Clause): who gives the AppImage away gives their sources or the address above with it |
| [appimagetool](https://github.com/AppImage/appimagetool) 1.9.1 | downloaded by `tools/package_linux.sh` for the `mksquashfs` in it, if this computer has none; not a part of the package | MIT; squashfs-tools GNU GPL 2.0 or later |
