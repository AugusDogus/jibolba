Changes of the native build to Aurora head; extern/CMakeLists.txt applies them in the order of their names. The older app has its own patch in `patches/aurora`.

| Patch | Why |
|---|---|
| 0001 | A picture of D_KrashKourse has 59,000 draws with 4.1 MB of vertices and 3.5 MB of indices, more than Aurora has room for. Too much data now ends the program with a message instead of silently. |
| 0002 | The game declares `__GDCurrentDL` as a plain variable. All its threads run on one thread of the system, so it needs no copy for each thread. |
| 0003 | `GXReadDrawSync` always gave 0. The game sets a token at the end of each picture and waits until it reads the one of the picture before: each question now gives the next token. |
| 0004 | The game goes back and forth between the arrays of its models, and Aurora copied an array again each time: 15 to 37 MB for one picture, now 2 to 3. An array that is changed within a picture needs `GXInvalidateVtxCache`. |

Every change of a patch gives a new folder in the store of the libraries (`extern/dependency_cache.cmake`). To work on Aurora itself, configure with `-DAURORA_DIR=` your own checkout.
