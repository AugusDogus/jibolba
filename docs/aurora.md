# Aurora

[Aurora](https://github.com/encounter/aurora) draws. The port uses its sources as they are: `extern/CMakeLists.txt` names a commit, and `-DAURORA_DIR=` takes your own checkout in its place. This page says what the build arranges around it, what the Look is made of, and what could be offered to Aurora so that the arrangements can go.

## What the port has in place of changes

| Aurora | The port | Where |
|---|---|---|
| `GXReadDrawSync` always gives 0. The game sets a token at the end of each picture and waits for the one of the picture before. | Functions of our own. Aurora keeps its versions under another name, like those of the OS. | `src/sdk/gx_idle.cpp`, names in `extern/CMakeLists.txt` |
| `__GDCurrentDL`, the display list being written, is a variable of each thread. The game declares it as a plain variable. | The game's name leads to Aurora's variable. All its threads run on one thread of the host. | `include/game/gx.h`, `src/sdk/gx_textures.cpp` |
| Aurora reserves 5 MiB for vertices and 2 MiB for indices. A picture above those limits ends the program. The two views in D_KrashKourse can need over 6 MB of vertices and 5 MB of indices. | The five streams each get 8 MiB. Three staging buffers together take 120 MiB. The arrays have space for the subdivided geometry and texture uploads can hold a 1024-square RGBA image with all its mips. | `extern/picture_room.h` |
| Each strip of a model is read by itself, and each display list wakes the thread that reads them: 20,000 and 4,000 in a picture. | Strips are joined when a model is loaded, and lists are handed over in pieces of 16 KB. | `HostList` in `src/data/chunk_converter.cpp`, `src/sdk/gx_lists.cpp` |
| A vertex array is copied again whenever the game comes back to it: 15 to 37 MB in one picture. | One name of a function in one file of Aurora leads to ours, which remembers the copies of a picture: less than 2 MB. | `src/sdk/gx_arrays.cpp` |
| The drawing thread looks for work every millisecond. | A header in front of one file lets it wait a second at a time; work wakes it. | `extern/idle_worker.h` |
| `aurora_begin_frame` asks every 0.1 ms whether one of the two pictures on their way is finished. | `BeginPicture` waits for that before it calls Aurora. The drawing thread tells it, by work that Aurora takes with a function of its own. | `CountPicture` in `src/sdk/gx_main.cpp` |
| Its threads have the priority of every program, and `aurora_end_frame` waits for the one that reads the commands. | `SDL_SetCurrentThreadPriority` leads to a function that gives them a higher one, and the first thread reads the commands itself (`GX_PROCESSING_DRAIN`): one thread less that has to wait for a processor. | `src/sdk/gx_main.cpp`, name in `extern/CMakeLists.txt` |
| A picture is handed to the screen as soon as it is drawn. | The function of WebGPU for that leads to ours, which waits for the time of the picture. So all other work of Aurora, 2 to 10 ms on a busy computer, is done before that time. | `Gx__SurfacePresent` in `src/sdk/gx_main.cpp`, name in `extern/CMakeLists.txt` |
| A draw waits for its pipeline, and nobody knows how long. | A header in front of one file measures the wait, for the player's log. | `extern/timed_pipelines.h` |
| The window is shown in the middle of the start, seconds before a picture on a busy computer. | `SDL_ShowWindow` leads to a function that does nothing, and `gx_main::Show` shows the window with a black picture. | `src/sdk/gx_main.cpp`, name in `extern/CMakeLists.txt` |
| An interface of the graphics driver gets one try. | The first one of Aurora's order is also named as the wanted one, so it is tried twice. | `Start` in `src/sdk/gx_main.cpp` |
| It takes OpenGL ES if Dawn says that it can draw into the window. Dawn always says so, but has no surface for Wayland, and a driver may refuse one of X11; the first picture then ends the program. | The question of WebGPU leads to a function that tries it, and refuses Mesa without a graphics card. After a no Aurora takes the next interface, or none, and the player is told. `EGL_PLATFORM` is x11 during the start if the window is one of X11. | `Gx__SurfaceCapabilities` and `Initialize` in `src/sdk/gx_main.cpp`, name in `extern/CMakeLists.txt` |
| Light at the corners of a triangle only. | The function of WebGPU that makes shaders leads to ours, which adds light by the pixel to the text of the shader. | `src/sdk/gx_lighting.cpp` |

All but the first two and `GX_PROCESSING_DRAIN` depend on names or texts inside Aurora. When a new version changes them, the build stops (`picture_room.h`, or an undefined function), or `tests/aurora/look.py` fails: it counts the bytes of the arrays and the shaders that could not be changed. A shader that `gx_lighting.cpp` does not know stays as it is, so the worst case is the console's light.

## The first start

A pipeline is a program for the graphics card, made from the settings with which something is drawn. Compiling one takes 10 to 100 ms, and the picture waits for it. Aurora keeps the settings of all that a computer has ever needed and compiles them when the program starts, on a thread of its own. So only the first start stopped, at 50 to 80 places in the menus and the first level.

Aurora also takes such settings from a file beside the program, `initial_pipeline_cache.db`, and needs no change for that. The build makes it from the 351 pipelines in `extern/pipelines.txt`. They cover the menus, the movies, all 44 levels, the ways of the story, wide pictures, the pictures in between, Remaster and what a player has met beyond that, in the order in which a new player needs them. It is the same file for every system and every graphics card, because it says what is to be compiled and has nothing that was compiled. The packages for players take it along.

Measured with all caches empty, that of the graphics driver too, by a program that writes down each time the game waited for a pipeline. The computer was busy: about 100 programs wanted its 32 threads.

| | without the list | with it |
|---|---:|---:|
| title, menu, new game (tape `newgame`, 2,400 retraces) | 52 times, 24.8 s | 4 times, 0.6 s |
| title, then ST1D1 (tape `ST1D1`, 2,700 retraces), three times | 82 to 84 times, 16.3 to 29.1 s | never |
| ST1D1 at once, as only a test starts it (500 retraces) | 54 times, 18.0 s | 33 times, 16.2 s |

The player's program itself on the way of the second line, two starts each, at a load of 20 to 75: the longest time between two pictures was 1.6 and 2.8 s without the list, 0.17 and 0.19 s with it.

- The last line is the limit of this way: Aurora has one thread for compiling, and the list is of use only if something comes before the level. What the game needs at once goes to the front of the queue.
- With four samples for each pixel Aurora compiles each pipeline twice, also for pictures with one sample: more than 600 in all, 20 to 24 s of one processor core at that load, beside the game and once for a computer.
- A pipeline that is not in the list costs no stop once the list is compiled: what needs it is left out of the pictures until it is ready, for some tenths of a second and once for a computer (`kWaitForList` in `src/sdk/gx_main.h`). While the list is compiled the pictures wait, or they would have holes. The log counts such pipelines, and the cache folder of a player who had some has them for `extern/pipelines.py add`. Input by chance does not find them all: the 305 that two kinds of it had needed in the levels lacked 22 of those on the ways of `tools/check routes`, 14 of them in the story. So these ways are played for the list, too.
- `extern/pipelines.sh` plays everything and makes the list anew. That is needed when Aurora changes the settings of its pipelines (the build stops and says so), and worth it when the game draws something in a new way; `extern/pipelines.sh --missing` tells, and `extern/pipelines.py add` puts what is missing at the end.
- The Look (below) has pipelines of its own, which cannot be in the list. The drawing thread makes them before the first picture (`gx_look::Start`). Waiting for the first scene caused a break in the sound at every start, because Aurora clears its cache folder of all that was unused by the time its list is compiled. [Remaster](remaster.md) prepares its extra pipelines on the drawing thread at startup if enabled, or when first switched on.

## The Look

`gx_main::Look` in `src/sdk/gx_main.h` has everything that the console's picture does not have. All of it can change between two pictures; only the number of samples (`Settings::msaa`) is fixed at the start, and the largest degree of anisotropy. `src/shell/picture_options.cpp` connects it with the Options menu. `OriginalLook()` with one sample is the console's picture, and what `tests/aurora/places.py` compares with the reference.

- **Occlusion, bloom, colour, sharpening** (`gx_look.cpp`): passes through `aurora/gfx.hpp`, for each view. The occlusion comes when the solid things are drawn (`Gx__SolidDrawn` in `Scene__Render`), so that water, glows and particles lie over it, and it leaves out the share of the fog, which it computes as GX does. What is solid among the late things, such as plants beside water, gets its own in a second round, but does not darken the ground around it. The rest comes when the scene is complete (`Gx__SceneDrawn`). Menus, texts and the display come after that and are not touched. With two players each half is a picture of its own. For the pictures in between, `gx_between.cpp` keeps these places with the commands.
- **Light by the pixel**: only for perspective draws with normals. The colour of light 7, which the game does not use, switches it, so the shaders are the same with and without.
- **Anisotropy**: the largest value of GX in the texture lists of the game, which Aurora takes for the one of its configuration. It counts only for textures with smaller copies of themselves.
- **Samples and resolution**: Aurora's configuration and `VISetFrameBufferScale`.
- Aurora's `AuroraReadback...` functions refuse to work with more than one sample, so `EndPictureAndRead` copies the picture itself.

## What could be offered to Aurora

Nothing of this has been posted. The patches in `docs/aurora/` are for commit f77492f, in Aurora's style. 0001 to 0003 are independent of each other but for their context lines: apply them in order. 0004 and 0005 fit onto the unchanged commit, alone or together. `cmake -DJIBOLBA_FAST_AURORA=ON` builds the port with these two. It is off, because the port wants Aurora as it is.

1. **0001, larger buffers.** `AURORA_VERTEX_BUFFER_SIZE`, `AURORA_INDEX_BUFFER_SIZE` and `AURORA_STORAGE_BUFFER_SIZE` can be defined by the build; the defaults stay. When a buffer is full, the program ends with a message in the log instead of a bare `abort()`. Takes the place of `picture_room.h`.
2. **0002, each array once.** The command processor remembers by address which arrays of the frame are in the storage buffer. Before, two models drawn in turn uploaded their arrays at each change. `GXInvalidateVtxCache` and the end of the frame forget them, as the console's vertex cache would. It asks one thing of a game: an array that changes within a frame needs `GXInvalidateVtxCache`, which the console needs too. Takes the place of `gx_arrays.cpp`.
3. **0003, light by the pixel.** `AuroraSetPixelLighting(true)`, off by default. The lit colours are computed again in the fragment shader; the vertex shader keeps its result for texture coordinates made from colours. Shaders without lights, without normals or with an orthographic projection stay the same. Takes the place of `gx_lighting.cpp`, but for the highlights.
4. **0004, new pipelines at the same time.** With `AuroraSetDrawsBlocking(true)` a picture is complete, but the reading of its commands stops at each pipeline that has to be compiled first. The first level needs 90 of them. Without any compiled before, its first 20 seconds had 172 and 179 gaps of more than 50 ms, together 17 and 22 s; with the patch 11 and 25, together 1.5 and 2.8 s (a busy Ryzen 9, RTX 3070 Ti, the driver's own cache off). The port has the list of pipelines in its place (above); the patch would still help where the list comes too late.
5. **0005, models stay on the graphics card.** Takes the place of `picture_room.h` and `gx_arrays.cpp`.
   - `GXSetStaticArray` and `GXCallStaticDisplayList` take data that never change, with a number for the content. They are copied to the graphics card once, the lists as triangles with an index for each corner, in a part of the shared buffers that stays (20 MiB). What is not used for 600 frames makes room again. With `AURORA_CHECK_STATIC=1` a change of the content ends the program.
   - A frame that needs more than its staging buffer goes on in another one, so the buffers can be small: 18 MiB for a frame, made when they are needed, and nothing ends the program any more. This was tried with buffers of 256 KB: the same pictures.
   - The indices of strips are written straight into the buffer; the thread that reads the commands is woken for each 16 KB, not for each draw; the thread that draws sets only what is new for a draw, and sleeps while there is nothing to do, where it woke up 1,000 times a second; a clear before the first draw becomes the begin of the pass.
   - It also repairs two faults: draws that are joined to more than 65,535 vertices got wrong indices, and `ByteBuffer` forgot its size when it was asked for no more room.

   Milliseconds of the processor for a picture of 960x720, all threads, on a quiet Ryzen 9 5950X (`tests/aurora/speed.sh`), without the Look and without a window; in brackets on the clock, when nothing waits. All rows but the first draw the same pictures to the last bit. The older app's numbers are the difference of two runs of different length, in a hidden window.

   | | ST1D1 | ST2RAA | D_KrashKourse | d_Vine |
   |---|---:|---:|---:|---:|
   | the older app, which runs the console's program | 17.3 (12.7) | 11.8 (8.1) | 25.3 (20.4) | 7.9 (5.6) |
   | the port before its lists were joined | 4.9 (3.4) | 3.1 (2.2) | 9.6 (7.0) | 1.9 (1.3) |
   | the port with Aurora as it is | 3.0 (1.8) | 1.9 (1.2) | 5.2 (3.2) | 1.2 (0.8) |
   | the same with 0005 | 1.9 (1.1) | 1.3 (0.7) | 2.8 (1.5) | 0.9 (0.5) |

To report without a patch:

- `GXSetDrawSync` and `GXReadDrawSync` are empty, and `GXSetDrawSyncCallback` is declared but not there. A general version would write the token as a command and call back when the command processor reaches it, as `GXSetDrawDone` does already. Our own functions are simpler, because this game only ever waits for the token before the last.
- `AuroraReadbackCaptureColor` could work with several samples: it needs only the resolved colours. The limit comes from the functions that read single points.
- `gfx::resolve_pass`, `push_encoder_task` and `push_custom_draw` were all that the Look needed. They worked as their comments say, also with several samples and from the game's thread while the commands are read on another.
