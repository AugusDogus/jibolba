#!/bin/sh
# build_dawn.sh PATCH HEADERS CMAKE_OPTION...: builds Dawn for Windows with mingw, in the folder of its sources, and leaves only ./built there: one static
# library with Direct3D 12, Direct3D 11 and Vulkan, and its headers. For windows.cmake. Needs git and Python; Dawn fetches the versions of its libraries
# that it names itself. HEADERS is the folder with what mingw's headers lack.
# Dawn's own packages for Windows are made with MSVC: this program could only use their C functions, and every player would need Microsoft's runtime libraries.
set -e
patch=$1 headers=$2; shift 2
cp -r "$headers" mingw_headers
export CCACHE_BASEDIR="$PWD" CCACHE_NOHASHDIR=1       # the folder has another name each time
GIT_CEILING_DIRECTORIES=$(dirname "$PWD") git apply --whitespace=nowarn "$patch"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_FLAGS=-isystem $PWD/mingw_headers -D_WIN32_WINNT=0x0A00 -DO_NONBLOCK=0" \
    -DDAWN_FETCH_DEPENDENCIES=ON -DDAWN_BUILD_MONOLITHIC_LIBRARY=STATIC -DDAWN_ENABLE_INSTALL=ON -DDAWN_BUILD_PROTOBUF=OFF -DDAWN_BUILD_SAMPLES=OFF \
    -DDAWN_BUILD_TESTS=OFF -DDAWN_USE_GLFW=OFF -DDAWN_USE_WINDOWS_UI=OFF -DTINT_BUILD_TESTS=OFF -DTINT_BUILD_CMD_TOOLS=OFF -DTINT_BUILD_GLSL_VALIDATOR=OFF "$@"
cmake --build build -j6 --target webgpu_dawn
cmake --install build --prefix built
cp LICENSE built
find . -mindepth 1 -maxdepth 1 ! -name built -exec rm -rf {} +
