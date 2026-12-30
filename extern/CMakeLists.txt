# Aurora (GX, VI, PAD, CARD on WebGPU): https://github.com/encounter/aurora, a fixed commit without any change to its sources, unless JIBOLBA_FAST_AURORA asks for one. What
# the port needs otherwise is below, and docs/aurora.md says what Aurora could offer in its place.
set(AURORA_REV f77492f74b0a81895511220bafa6bdc7e8bb9734)
set(AURORA_SHA256 516201035e9ba621f4e363461e0f85f5d212100d8f17061aef2d0f1cc76e4c7d)
option(JIBOLBA_FAST_AURORA "Change Aurora with 0004 and 0005 of docs/aurora: new pipelines are compiled at the same time, and a third to a half less work for a picture (docs/aurora.md)" OFF)
set(AURORA_DIR "" CACHE PATH "Your own checkout of Aurora, used in place of the pinned one")
if(AURORA_DIR)
  set(aurora ${AURORA_DIR})
elseif(JIBOLBA_FAST_AURORA)
  file(GLOB patches CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/docs/aurora/000[45]-*.patch)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${patches})
  set(JIBOLBA_DEPENDENCY_KEY "")
  foreach(patch IN LISTS patches)
    file(SHA256 ${patch} sum)
    string(APPEND JIBOLBA_DEPENDENCY_KEY ${sum})
  endforeach()
  find_program(GIT git REQUIRED)
  # without the ceiling git would look for a repository above the folder and leave everything out that is not in it
  jibolba_dependency(aurora https://github.com/encounter/aurora/archive/${AURORA_REV}.tar.gz SHA256=${AURORA_SHA256} aurora
    ${CMAKE_COMMAND} -E env "GIT_CEILING_DIRECTORIES=${JIBOLBA_DEPS}" ${GIT} apply --whitespace=nowarn ${patches})
  unset(JIBOLBA_DEPENDENCY_KEY)
else()
  jibolba_dependency(aurora https://github.com/encounter/aurora/archive/${AURORA_REV}.tar.gz SHA256=${AURORA_SHA256} aurora)
endif()

if(WIN32)
  include(windows.cmake)
endif()
if(LINUX_SYSROOT)
  set(BUILD_SHARED_LIBS OFF)      # zlib too goes into the program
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
# src/sdk has OS, cache, ARAM and VI functions and the draw sync tokens of its own, and the game must get those. Aurora keeps its versions for itself under another name.
foreach(name OSInit OSGetTime OSGetTick OSGetSystemTime OSGetArenaLo OSGetArenaHi OSSetArenaLo OSSetArenaHi OSTicksToCalendarTime OSCalendarTimeToTicks OSInitAlloc OSCreateHeap
    OSDestroyHeap OSSetCurrentHeap OSAddToHeap OSAllocFromHeap OSAllocFixed OSFreeToHeap OSAllocFromArenaLo OSAllocFromArenaHi OSCheckHeap OSDumpHeap OSReferentSize OSVisitAllocated
    OSGetPhysicalMemSize DCFlushRange DCFlushRangeNoSync DCInvalidateRange DCStoreRange DCStoreRangeNoSync DCTouchRange DCZeroRange ICInvalidateRange
    ARInit ARAlloc ARFree ARCheckInit ARGetSize ARGetStorageAddress ARQInit ARQPostRequest VIInit VIConfigure VIConfigurePan VIFlush VIGetTvFormat GXSetDrawSync GXReadDrawSync)
  add_compile_definitions(${name}=Aurora__${name})
endforeach()
# All shaders are made by this function of WebGPU. src/sdk/gx_lighting.cpp takes its place, to light by the pixel.
add_compile_definitions(wgpuDeviceCreateShaderModule=Gx__CreateShaderModule)
# And this one says whether a window can be drawn into. src/sdk/gx_main.cpp tries it for OpenGL ES, where Dawn only finds out later.
add_compile_definitions(wgpuSurfaceGetCapabilities=Gx__SurfaceCapabilities)
# And this one hands a picture to the screen. src/sdk/gx_main.cpp waits there for its time.
add_compile_definitions(wgpuSurfacePresent=Gx__SurfacePresent)
add_subdirectory(${aurora} aurora EXCLUDE_FROM_ALL SYSTEM)
# Keep Dawn's resource checks and robust shader access in optimized builds.
# Aurora's device setup otherwise explicitly disables both, including for
# the port's custom passes. Leave its command reader and GX checks alone.
set_property(SOURCE ${aurora}/lib/webgpu/gpu.cpp TARGET_DIRECTORY aurora_core APPEND PROPERTY COMPILE_OPTIONS -UNDEBUG)
if(WIN32)
  jibolba_aurora_for_mingw()
endif()
# Aurora shows its window in the middle of its start, long before there is a picture. gx_main::Show does it later.
set_property(SOURCE ${aurora}/lib/window.cpp TARGET_DIRECTORY aurora_core APPEND PROPERTY COMPILE_DEFINITIONS SDL_ShowWindow=Gx__ShowLater)
# Its threads ask for a processor as all programs do. src/sdk/gx_main.cpp puts them in front for a player.
set_property(SOURCE ${aurora}/lib/thread.cpp TARGET_DIRECTORY aurora_core APPEND PROPERTY COMPILE_DEFINITIONS SDL_SetCurrentThreadPriority=Gx__ThreadPriority)
if(LINUX_SYSROOT)
  add_library(older_glibc STATIC older_glibc.c)
  set_property(TARGET dawn::webgpu_dawn APPEND PROPERTY INTERFACE_LINK_LIBRARIES $<LINK_ONLY:older_glibc>)
endif()

if(NOT EXISTS ${aurora}/lib/gx/static_geometry.hpp)       # the changed one has both
  # The room for one picture (picture_room.h).
  foreach(target aurora_core aurora_gx)
    target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/picture_room.h>")
    target_compile_definitions(${target} PRIVATE AURORA_RESOURCES="${aurora}/lib/gfx/resources.hpp" AURORA_FRAME="${aurora}/lib/gfx/frame.hpp")
  endforeach()
  # The drawing thread sleeps while there is nothing to draw (idle_worker.h).
  set_property(SOURCE ${aurora}/lib/gfx/render_worker.cpp TARGET_DIRECTORY aurora_gx APPEND PROPERTY COMPILE_OPTIONS -include ${CMAKE_CURRENT_SOURCE_DIR}/idle_worker.h)
  set_property(SOURCE ${aurora}/lib/gfx/render_worker.cpp TARGET_DIRECTORY aurora_gx APPEND PROPERTY COMPILE_DEFINITIONS AURORA_RENDER_WORKER="${aurora}/lib/gfx/render_worker.hpp")
  # What is new to draw may wait for its pipeline. How long, is measured (timed_pipelines.h).
  set_property(SOURCE ${aurora}/lib/gfx/pipeline_cache.cpp TARGET_DIRECTORY aurora_gx APPEND PROPERTY COMPILE_OPTIONS -include ${CMAKE_CURRENT_SOURCE_DIR}/timed_pipelines.h)
  # The reader of the commands copies a vertex array again each time the game comes back to it. src/sdk/gx_arrays.cpp gives it the copy that is there.
  set_property(SOURCE ${aurora}/lib/gx/command_processor.cpp TARGET_DIRECTORY aurora_gx APPEND PROPERTY COMPILE_DEFINITIONS push_storage=push_storage_once)
endif()

# The pipelines that the game needs, for Aurora to compile from the first moment on: otherwise the first start on a computer stops at each new one (docs/aurora.md).
# Aurora looks for this name beside the program, in an app for macOS in its Resources; whoever puts a package together takes it along.
option(JIBOLBA_PIPELINES "Put the list of the game's pipelines beside the program, so that its first start does not stop to compile them" ON)
if(JIBOLBA_PIPELINES)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(pipelines ${CMAKE_BINARY_DIR}/initial_pipeline_cache.db)
  add_custom_command(OUTPUT ${pipelines} COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/pipelines.py make ${pipelines} ${aurora}
    DEPENDS pipelines.py pipelines.txt ${aurora}/lib/gfx/clear.hpp ${aurora}/lib/gx/pipeline.hpp ${aurora}/lib/gfx/pipeline_cache.cpp VERBATIM)
  add_custom_target(pipelines DEPENDS ${pipelines})
else()
  file(REMOVE ${CMAKE_BINARY_DIR}/initial_pipeline_cache.db)
endif()
