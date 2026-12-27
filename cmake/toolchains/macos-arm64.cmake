# macOS 13 or newer on Apple's processors, compiled on any computer with zig. On a Mac no toolchain file is needed.
# For checking that everything compiles and links, not for programs to give away: zig's linker for macOS (0.17.1) sorts the global constructors by the
# names of the files, and the program would stop at the check of their order (src/probe). lld keeps the order of the link, as Apple's linker does.
set(CMAKE_SYSTEM_NAME Darwin)
set(CMAKE_SYSTEM_PROCESSOR arm64)
set(JIBOLBA_ZIG_TARGET aarch64-macos.13.0)
include(${CMAKE_CURRENT_LIST_DIR}/zig.cmake)
set(CMAKE_OSX_SYSROOT "" CACHE STRING "zig brings the headers")
set(CMAKE_OSX_DEPLOYMENT_TARGET "" CACHE STRING "part of zig's name for the system")
set(JIBOLBA_MOVIES OFF CACHE STRING "zig's linker does not know the options with which FFmpeg makes shared libraries for macOS")
