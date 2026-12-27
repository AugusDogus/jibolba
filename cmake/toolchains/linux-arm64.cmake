# Linux on 64-bit ARM, glibc 2.31 or newer, compiled on any computer with zig.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(JIBOLBA_ZIG_TARGET aarch64-linux-gnu.2.31)
include(${CMAKE_CURRENT_LIST_DIR}/zig.cmake)
# As the compilers of the distributions do it: a program that can be loaded anywhere.
string(APPEND CMAKE_C_FLAGS_INIT " -fPIE")
string(APPEND CMAKE_CXX_FLAGS_INIT " -fPIE")
set(CMAKE_EXE_LINKER_FLAGS_INIT -pie)
