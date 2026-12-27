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
  # One program without DLLs of its own, but for Dawn: that is made with MSVC, and only its C interface fits to the C++ of this program.
  # extern/windows has what Aurora takes from its C++ interface.
  set(BUILD_SHARED_LIBS OFF)
  set(AURORA_SDL3_PROVIDER vendor CACHE STRING "" FORCE)
  set(AURORA_SDL3_LINKAGE static CACHE STRING "" FORCE)
  set(AURORA_DAWN_PROVIDER package CACHE STRING "" FORCE)
  set(AURORA_DAWN_PACKAGE_URL https://github.com/encounter/dawn/releases/download/v20260807.225922/dawn-windows-amd64.tar.gz CACHE STRING "" FORCE)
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
add_compile_options(-O2 -g1 -fno-caret-diagnostics -fdebug-compilation-dir=. -w)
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
  target_include_directories(aurora_core BEFORE PRIVATE windows)
  target_include_directories(aurora_os BEFORE PRIVATE windows)
  # names of MSVC libraries: comsuppw is a part of mingw headers, the others have other files
  foreach(property LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
    get_target_property(libraries aurora_core ${property})
    list(TRANSFORM libraries REPLACE "comsuppw\\.lib" "oleaut32")
    list(TRANSFORM libraries REPLACE "(wbemuuid|ntdll|DXGI)\\.lib" "\\1")
    list(TRANSFORM libraries REPLACE "DXGI" "dxgi")
    set_target_properties(aurora_core PROPERTIES ${property} "${libraries}")
  endforeach()
  # Dawn and the compiler of Direct3D 12, which Dawn loads by itself, stand beside the programs.
  get_target_property(dll dawn::webgpu_dawn IMPORTED_LOCATION_RELEASE)
  cmake_path(GET dll PARENT_PATH dlls)
  file(COPY ${dll} ${dlls}/dxcompiler.dll ${dlls}/dxil.dll DESTINATION ${CMAKE_BINARY_DIR})
endif()
