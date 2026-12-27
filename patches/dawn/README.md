The change of the port to Dawn, for Windows only; `extern/build_dawn.sh` applies it.

| Patch | Why |
|---|---|
| 0001-mingw | Dawn is made for MSVC. The headers of mingw lack two newer shader models, an operator for flags and what others include by the way. Nothing else changes. |
