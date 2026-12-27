# Aurora (GX, VI, PAD, CARD on WebGPU): https://github.com/encounter/aurora, a fixed commit plus the patches in patches/aurora-head.
# Its sources are unpacked and patched in the folder of dependency_cache.cmake, not here.
set(AURORA_REV f77492f74b0a81895511220bafa6bdc7e8bb9734)
set(AURORA_SHA256 516201035e9ba621f4e363461e0f85f5d212100d8f17061aef2d0f1cc76e4c7d)

file(GLOB patches CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/patches/aurora-head/*.patch)
list(SORT patches)
set(JIBOLBA_DEPENDENCY_KEY "")
foreach(patch IN LISTS patches)
  file(SHA256 ${patch} sum)
  string(APPEND JIBOLBA_DEPENDENCY_KEY ${sum})
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${patches})
set(change)
if(patches)
  find_program(GIT git REQUIRED)
  # without the ceiling git would look for a repository above the folder and leave everything out that is not in it
  set(change ${CMAKE_COMMAND} -E env "GIT_CEILING_DIRECTORIES=${JIBOLBA_DEPS}" ${GIT} apply --whitespace=nowarn ${patches})
endif()
set(AURORA_DIR "" CACHE PATH "Your own checkout of Aurora, used as it is in place of the pinned one")
if(AURORA_DIR)
  set(aurora ${AURORA_DIR})
else()
  jibolba_dependency(aurora https://github.com/encounter/aurora/archive/${AURORA_REV}.tar.gz SHA256=${AURORA_SHA256} aurora ${change})
endif()
unset(JIBOLBA_DEPENDENCY_KEY)

if(WIN32)
  include(windows.cmake)
endif()

set(AURORA_ENABLE_DVD OFF CACHE BOOL "" FORCE)      # src/sdk/dvd.cpp reads the image
set(AURORA_ENABLE_THP OFF CACHE BOOL "" FORCE)
set(AURORA_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(AURORA_ENABLE_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TRACY_ENABLE OFF CACHE BOOL "" FORCE)
# The same version of the C++ libraries for everybody, whatever is installed; C libraries of the system are used where there are any.
foreach(library absl fmt Tracy xxHash nlohmann_json)
  set(CMAKE_DISABLE_FIND_PACKAGE_${library} ON)
endforeach()
if(APPLE)
  # Nothing of Homebrew or MacPorts: after their next update the program would not start any more, and it would not start on another Mac.
  list(APPEND CMAKE_IGNORE_PREFIX_PATH /usr/local /opt/homebrew /opt/local)
  set(CMAKE_DISABLE_FIND_PACKAGE_PkgConfig ON)
  # Aurora's threads are std::jthread, which Apple's C++ library (Xcode 16) has only with this option. All of it is in the headers.
  add_compile_options($<$<COMPILE_LANGUAGE:CXX,OBJCXX>:-fexperimental-library>)
endif()

# Optimized in every build, without the sanitizers: they are for the game. NDEBUG: Aurora's own debug checks stop at things the game may do.
# -O3: it puts its small functions for the buffers of a picture into the loops that call them for each vertex, which is a third of the work of the thread that reads the commands.
add_compile_options(-O3 -g1 -fno-caret-diagnostics -fdebug-compilation-dir=. -w)
add_compile_definitions(NDEBUG)
# src/sdk has OS, cache, ARAM and VI functions of its own, and the game must get those. Aurora keeps its versions for itself under another name.
foreach(name OSInit OSGetTime OSGetTick OSGetSystemTime OSGetArenaLo OSGetArenaHi OSSetArenaLo OSSetArenaHi OSTicksToCalendarTime OSCalendarTimeToTicks OSInitAlloc OSCreateHeap
    OSDestroyHeap OSSetCurrentHeap OSAddToHeap OSAllocFromHeap OSAllocFixed OSFreeToHeap OSAllocFromArenaLo OSAllocFromArenaHi OSCheckHeap OSDumpHeap OSReferentSize OSVisitAllocated
    OSGetPhysicalMemSize DCFlushRange DCFlushRangeNoSync DCInvalidateRange DCStoreRange DCStoreRangeNoSync DCTouchRange DCZeroRange ICInvalidateRange
    ARInit ARAlloc ARFree ARCheckInit ARGetSize ARGetStorageAddress ARQInit ARQPostRequest VIInit VIConfigure VIConfigurePan VIFlush VIGetTvFormat)
  add_compile_definitions(${name}=Aurora__${name})
endforeach()
add_subdirectory(${aurora} aurora EXCLUDE_FROM_ALL SYSTEM)
if(WIN32)
  jibolba_aurora_for_mingw()
endif()
