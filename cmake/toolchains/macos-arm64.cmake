# macOS 13 or newer on Apple's processors, compiled on any computer with zig. On a Mac no toolchain file is needed.
set(CMAKE_SYSTEM_NAME Darwin)
set(CMAKE_SYSTEM_PROCESSOR arm64)
set(JIBOLBA_ZIG_TARGET aarch64-macos.13.0)
include(${CMAKE_CURRENT_LIST_DIR}/zig.cmake)
set(CMAKE_OSX_SYSROOT "" CACHE STRING "zig brings the headers")
set(CMAKE_OSX_DEPLOYMENT_TARGET "" CACHE STRING "part of zig's name for the system")
