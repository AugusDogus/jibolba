# Linux on x86-64 for the computers of other people: every distribution with glibc 2.28 (2018) or newer. clang of this computer, and the headers and libraries
# of the older system in LINUX_SYSROOT (environment or -D), which tools/linux_sysroot.py makes. What an installation may lack or have in another version
# (SDL, FreeType, libpng, SQLite, zstd, the C++ library) is built from its sources and goes into the program. tools/package_linux.sh uses this.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
if(NOT LINUX_SYSROOT)
  set(LINUX_SYSROOT "$ENV{LINUX_SYSROOT}")
endif()
set(LINUX_SYSROOT "${LINUX_SYSROOT}" CACHE PATH "Folder made by tools/linux_sysroot.py")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES LINUX_SYSROOT)
if(NOT EXISTS "${LINUX_SYSROOT}/usr/include")
  message(FATAL_ERROR "There are no headers at '${LINUX_SYSROOT}'. Make them with tools/linux_sysroot.py FOLDER and set LINUX_SYSROOT to the folder.")
endif()
set(CMAKE_SYSROOT ${LINUX_SYSROOT})
set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_C_COMPILER_TARGET x86_64-linux-gnu)
set(CMAKE_CXX_COMPILER_TARGET x86_64-linux-gnu)
# The linker belongs to the compiler's flags, because extern/movies.cmake takes those along to FFmpeg's own build.
set(CMAKE_C_FLAGS_INIT "--gcc-install-dir=${LINUX_SYSROOT}/opt/rh/gcc-toolset-13/root/usr/lib/gcc/x86_64-redhat-linux/13 --start-no-unused-arguments -fuse-ld=lld --end-no-unused-arguments")
set(CMAKE_CXX_FLAGS_INIT "${CMAKE_C_FLAGS_INIT}")
# The C++ library in the program stays its own: a graphics driver brings that of the system.
set(CMAKE_EXE_LINKER_FLAGS_INIT "--start-no-unused-arguments -static-libstdc++ -static-libgcc --end-no-unused-arguments -Wl,--exclude-libs,ALL")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
# pkg-config of this computer, but only what the older system has
set(ENV{PKG_CONFIG_DIR} "")
set(ENV{PKG_CONFIG_LIBDIR} "${LINUX_SYSROOT}/usr/lib64/pkgconfig:${LINUX_SYSROOT}/usr/share/pkgconfig")
set(ENV{PKG_CONFIG_SYSROOT_DIR} "${LINUX_SYSROOT}")
