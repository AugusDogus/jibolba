# 64-bit Windows with the C++ ABI of the other systems, never MSVC's: the game needs its order of arguments.
# LLVM_MINGW (environment or -D) is an unpacked release of https://github.com/mstorsjo/llvm-mingw for the computer that compiles (tried: 20261215, ucrt).
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(triple x86_64-w64-mingw32)
if(NOT LLVM_MINGW)
  set(LLVM_MINGW "$ENV{LLVM_MINGW}")
endif()
set(LLVM_MINGW "${LLVM_MINGW}" CACHE PATH "Folder of llvm-mingw")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES LLVM_MINGW)
if(NOT EXISTS "${LLVM_MINGW}/bin")
  message(FATAL_ERROR "The Windows build needs llvm-mingw, and there is none at '${LLVM_MINGW}'. Unpack a release of "
    "https://github.com/mstorsjo/llvm-mingw and set LLVM_MINGW to its folder.")
endif()
set(CMAKE_C_COMPILER ${LLVM_MINGW}/bin/${triple}-clang)
set(CMAKE_CXX_COMPILER ${LLVM_MINGW}/bin/${triple}-clang++)
set(CMAKE_RC_COMPILER ${LLVM_MINGW}/bin/${triple}-windres)
# One file that runs without the DLLs of the compiler.
set(CMAKE_EXE_LINKER_FLAGS_INIT -static)
set(CMAKE_FIND_ROOT_PATH ${LLVM_MINGW}/${triple})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
# pkg-config would find the libraries of the computer that compiles.
set(CMAKE_DISABLE_FIND_PACKAGE_PkgConfig ON)
