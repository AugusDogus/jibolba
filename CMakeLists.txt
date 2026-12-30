# Jibolba: the game's source, compiled for the host. The console's program comes from the same source by configure.py and ninja.
cmake_minimum_required(VERSION 3.24)
if(NOT CMAKE_C_COMPILER AND NOT DEFINED ENV{CC})
  set(CMAKE_C_COMPILER clang)
endif()
if(NOT CMAKE_CXX_COMPILER AND NOT DEFINED ENV{CXX})
  set(CMAKE_CXX_COMPILER clang++)
endif()
# Libraries of others are fetched once for all builds and clones.
list(APPEND CMAKE_PROJECT_TOP_LEVEL_INCLUDES ${CMAKE_CURRENT_LIST_DIR}/extern/dependency_cache.cmake)
if(CMAKE_HOST_APPLE AND NOT CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET 13.0 CACHE STRING "Oldest macOS on which the program runs")
  # Named, because without it Apple's clang looks into /usr/local/include first and finds other versions of the libraries there (Homebrew's).
  set(CMAKE_OSX_SYSROOT macosx CACHE STRING "The SDK")
endif()
project(jibolba LANGUAGES C CXX)
# g++ and MSVC evaluate arguments from right to left; 13 places of the game would swap values.
if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang" OR MSVC)
  message(FATAL_ERROR "The game needs clang with the Itanium C++ ABI (on Windows the mingw target), not ${CMAKE_CXX_COMPILER_ID}.")
endif()

set(JIBOLBA_SANITIZE OFF CACHE STRING "ON: AddressSanitizer and UndefinedBehaviorSanitizer; memory: MemorySanitizer; strict: every check of UndefinedBehaviorSanitizer; casts: objects used as one of another class")
if(CMAKE_CROSSCOMPILING AND NOT WIN32 AND NOT ARM64_SYSROOT AND NOT LINUX_SYSROOT)
  option(JIBOLBA_AURORA "Build Aurora, which draws the pictures" OFF)      # not tried yet for other systems
else()
  option(JIBOLBA_AURORA "Build Aurora, which draws the pictures" ON)
endif()

# Settings of this one folder, not in the repository.
include(${CMAKE_SOURCE_DIR}/local.cmake OPTIONAL)
option(JIBOLBA_PRIVATE_DESKTOP "Programs find neither the display nor the speakers of whoever sits at the computer (for unattended tests)" OFF)
if(JIBOLBA_PRIVATE_DESKTOP AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_library(private_desktop OBJECT tests/private_desktop.c)
  link_libraries($<TARGET_OBJECTS:private_desktop>)
endif()

# ---- Compiler ----
find_program(CCACHE ccache)
if(CCACHE)
  # Paths count from this folder, so that several clones share what they compile.
  set(CMAKE_C_COMPILER_LAUNCHER ${CCACHE} base_dir=${CMAKE_SOURCE_DIR} hash_dir=false compiler_type=clang)
  set(CMAKE_CXX_COMPILER_LAUNCHER ${CMAKE_C_COMPILER_LAUNCHER})
endif()
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_BUILD_TYPE "" CACHE STRING "Not used: the flags are the same for everybody" FORCE)

# The same floating point results on every system: no contraction, never -ffast-math.
set(COMMON_FLAGS -fsigned-char -fwrapv -fno-strict-aliasing -fno-strict-return -fno-delete-null-pointer-checks -ffp-contract=off
  -ftrivial-auto-var-init=zero -fno-caret-diagnostics -fdebug-compilation-dir=.)
if(WIN32)
  list(APPEND COMMON_FLAGS -mno-ms-bitfields)
endif()
if(JIBOLBA_SANITIZE)
  set(BUILD_FLAGS -O1 -g -fno-omit-frame-pointer)
  if(JIBOLBA_SANITIZE STREQUAL "memory")
    # Reads of memory that nobody has written. Destroyed objects do not count: the game's pools look into them on purpose.
    set(SANITIZE_FLAGS -fsanitize=memory -fsanitize-recover=memory -fsanitize-memory-track-origins -fno-sanitize-memory-use-after-dtor
      -fsanitize-ignorelist=${CMAKE_SOURCE_DIR}/cmake/msan_ignore.txt)
  elseif(JIBOLBA_SANITIZE STREQUAL "casts")
    set(SANITIZE_FLAGS -fsanitize=vptr -fsanitize-ignorelist=${CMAKE_SOURCE_DIR}/cmake/casts_ignore.txt)      # an object that is used as one of a class that it does not have
    add_link_options(-Wl,--unresolved-symbols=ignore-in-object-files)     # type information of six base classes whose first virtual function no source has
  elseif(JIBOLBA_SANITIZE STREQUAL "strict")
    set(SANITIZE_FLAGS -fsanitize=undefined -fno-sanitize=vptr,return)      # vptr needs run-time type information, return cannot go on
  else()
    # return, vptr, function, alignment, shift-base: known findings of the original source; "strict" lists them
    # Local objects have to stay on the stack, whose addresses are script cells: no copies elsewhere to find their use after a return.
    set(SANITIZE_FLAGS -fsanitize=address,undefined -fno-sanitize=return,vptr,function,alignment,shift-base
      -fsanitize-address-use-after-return=never)
  endif()
else()
  set(BUILD_FLAGS -O2 -g1)
  set(SANITIZE_FLAGS)
endif()
set(RTTI_FLAG -fno-rtti)
if(JIBOLBA_SANITIZE STREQUAL "casts")
  set(RTTI_FLAG -frtti)
endif()
set(GAME_INCLUDES ${CMAKE_SOURCE_DIR}/include ${CMAKE_SOURCE_DIR}/src)
# Z_PREFIX: the game brings zlib 1.1.4, whose functions must not take the place of those that other libraries of the program call.
set(GAME_DEFINES BUILD_VERSION=0 VERSION_G2FE78 Z_PREFIX)
foreach(name zlibVersion zError z_errmsg _length_code _dist_code inflate_mask)     # those that Z_PREFIX forgets
  list(APPEND GAME_DEFINES ${name}=Game__${name})
endforeach()

# Flags of everything that is written in the C++ of the game.
set(GAME_FLAGS -std=gnu++98 ${COMMON_FLAGS} ${BUILD_FLAGS} ${SANITIZE_FLAGS} -fwritable-strings -fno-exceptions ${RTTI_FLAG} -fno-threadsafe-statics
  "SHELL:-include ${CMAKE_SOURCE_DIR}/include/port/game_new.h" "SHELL:-include ${CMAKE_SOURCE_DIR}/src/clib/game_libc.h" -Wno-everything -Werror=class-varargs -Werror=int-conversion -Werror=return-type -Wno-return-type-c-linkage
  -Werror=int-to-pointer-cast -Werror=int-to-void-pointer-cast)

# ---- The units of the game, in the console's order ----
# The console runs their constructors from the last unit of units.tsv to the first. ELF and Mach-O run them in link order, MinGW in the reverse.
set(GAME_UNITS)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/config/G2FE78/units.tsv)
file(STRINGS config/G2FE78/units.tsv rows REGEX "^\\.text\t")
foreach(row IN LISTS rows)
  if(row MATCHES "^\\.text\t[^\t]+\t[^\t]+\t([a-z0-9_]+)\t")       # a name in brackets is a library
    list(PREPEND GAME_UNITS ${CMAKE_MATCH_1})
  endif()
endforeach()
list(REMOVE_DUPLICATES GAME_UNITS)
file(GLOB unit_files CONFIGURE_DEPENDS src/game/units/*.cpp)
list(LENGTH unit_files files)
list(LENGTH GAME_UNITS units)
if(NOT files EQUAL units)
  message(FATAL_ERROR "units.tsv names ${units} units, src/game/units has ${files}.")
endif()
list(JOIN GAME_UNITS "\",\n\"" lines)
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/gen/unit_order.inc CONTENT "\"${lines}\"\n" @ONLY)
set(sources)
foreach(unit IN LISTS GAME_UNITS)
  set(file ${CMAKE_SOURCE_DIR}/src/game/units/${unit}.cpp)
  set_source_files_properties(${file} PROPERTIES COMPILE_DEFINITIONS PORT_UNIT="${unit}")
  if(WIN32)
    list(PREPEND sources ${file})
  else()
    list(APPEND sources ${file})
  endif()
endforeach()
add_library(game_units OBJECT ${sources})
target_include_directories(game_units PRIVATE ${GAME_INCLUDES})
target_compile_definitions(game_units PRIVATE ${GAME_DEFINES} main=Game__Main)
target_compile_options(game_units PRIVATE ${GAME_FLAGS} "SHELL:-include ${CMAKE_SOURCE_DIR}/src/probe/unit_probe.h")

# ---- What the game expects around its units ----
add_library(game_glue OBJECT src/libsn/commons.cpp src/clib/c_names.cpp src/clib/cxx_names.cpp)
target_include_directories(game_glue PRIVATE ${GAME_INCLUDES})
target_compile_definitions(game_glue PRIVATE ${GAME_DEFINES})
target_compile_options(game_glue PRIVATE ${GAME_FLAGS})
# The game has an errno of its own. lld would show it to the system's libraries: libm and libpthread bind to it in place of theirs.
set_source_files_properties(src/libsn/commons.cpp PROPERTIES COMPILE_OPTIONS -fvisibility=hidden)

# Files of the console's C library that are used as they are: qsort leaves equal elements in another order than the host's.
add_library(console_libc OBJECT src/xml/xml.c src/libc/ctype_.c src/libc/qsort.c)
target_compile_options(console_libc PRIVATE ${COMMON_FLAGS} ${BUILD_FLAGS} -w)
set_source_files_properties(src/libc/ctype_.c src/libc/qsort.c PROPERTIES COMPILE_OPTIONS "-include;stddef.h;-Dqsort=Game__Qsort"
  INCLUDE_DIRECTORIES ${CMAKE_SOURCE_DIR}/include/newlib)
set_property(SOURCE src/libc/ctype_.c APPEND PROPERTY COMPILE_DEFINITIONS _ctype_=Game__CharacterClasses)     # the name in game/string.h

# The console's C library alone, without the game: its results are the same on every system.
add_executable(libc_test tests/libc/libc_test.cpp src/clib/console_math.cpp src/clib/console_text.cpp src/libc/qsort.c)
target_include_directories(libc_test PRIVATE ${GAME_INCLUDES})
target_compile_options(libc_test PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++20> ${COMMON_FLAGS} ${BUILD_FLAGS} ${SANITIZE_FLAGS} -w)
target_link_options(libc_test PRIVATE ${SANITIZE_FLAGS})

# What waits between the game and the sound device, with clocks that differ. No device is opened.
add_executable(sound_test tests/sound/queue_test.cpp src/shell/sound_queue.cpp)
target_include_directories(sound_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_compile_options(sound_test PRIVATE -std=gnu++20 ${COMMON_FLAGS} ${BUILD_FLAGS} ${SANITIZE_FLAGS} -w)
target_link_options(sound_test PRIVATE ${SANITIZE_FLAGS})
add_executable(beat_test tests/shell/beat_test.cpp src/shell/beat.cpp src/shell/sound_queue.cpp)
target_include_directories(beat_test PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_compile_options(beat_test PRIVATE -std=gnu++20 ${COMMON_FLAGS} ${BUILD_FLAGS} ${SANITIZE_FLAGS} -w)
target_link_options(beat_test PRIVATE ${SANITIZE_FLAGS})

# ---- The port ----
file(GLOB port_sources CONFIGURE_DEPENDS src/data/*.cpp src/sdk/*.cpp src/options/*.cpp src/clib/console_*.cpp src/probe/*.cpp)
list(FILTER port_sources EXCLUDE REGEX "/(gx_|null_)[^/]*$")
add_library(port OBJECT ${port_sources})
set_source_files_properties(src/options/options_menu.cpp src/options/lost_message.cpp src/options/wheel_menu.cpp PROPERTIES COMPILE_OPTIONS -fno-sized-deallocation)    # the game's heap has the plain delete only
target_include_directories(port PUBLIC ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/include ${CMAKE_BINARY_DIR}/gen)
# The network that enlarges the logo and selected surface maps. The sanitizers would make minutes of its seconds.
file(READ src/options/enlarger/animevideov3_x4.f16 numbers HEX)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/options/enlarger/animevideov3_x4.f16)
string(REGEX REPLACE "(..)(..)(..)(..)" "0x\\4\\3\\2\\1,\n" numbers "${numbers}")
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/gen/enlarger_numbers.inc CONTENT "${numbers}" @ONLY)
add_library(enlarger STATIC src/options/enlarger/enlarger.cpp)
target_include_directories(enlarger PRIVATE ${CMAKE_BINARY_DIR}/gen)
target_compile_options(enlarger PRIVATE -std=gnu++20 ${COMMON_FLAGS} ${BUILD_FLAGS} -O2 -fno-sanitize=all -fno-exceptions ${RTTI_FLAG} -w)
target_compile_definitions(port PUBLIC ${GAME_DEFINES})
# This folder is for "tests/..." only. With -I, a Mac takes the file VERSION in it for the header <version>: the names of its files know no capitals.
target_compile_options(port PUBLIC -iquote${CMAKE_SOURCE_DIR} -std=gnu++20 ${COMMON_FLAGS} ${BUILD_FLAGS} ${SANITIZE_FLAGS} -fno-exceptions ${RTTI_FLAG} -fwritable-strings -w)

# Stubs for the functions of the console's libraries that nothing else has. They are weak and in an archive: link it behind everything that has real ones.
file(GLOB null_sources CONFIGURE_DEPENDS src/sdk/null_*.cpp)
add_library(null_sdk STATIC ${null_sources})
target_include_directories(null_sdk PRIVATE $<TARGET_PROPERTY:port,INTERFACE_INCLUDE_DIRECTORIES>)
target_compile_definitions(null_sdk PRIVATE $<TARGET_PROPERTY:port,INTERFACE_COMPILE_DEFINITIONS>)
target_compile_options(null_sdk PRIVATE $<FILTER:$<TARGET_PROPERTY:port,INTERFACE_COMPILE_OPTIONS>,EXCLUDE,^-w$> -Wno-everything)  # -w would also hide the errors of null_call.h

# jibolba_program(NAME source...): a program with the whole game in it. With the default linker: what lld 23 makes of the build without sanitizers
# dies in the dynamic loader (seen with glibc on Arch).
function(jibolba_program name)
  add_executable(${name} ${ARGN})
  # older systems keep threads and dladdr in libraries of their own
  target_link_libraries(${name} PRIVATE port game_units game_glue console_libc null_sdk enlarger ${CMAKE_DL_LIBS} $<$<PLATFORM_ID:Linux>:pthread>)
  target_link_options(${name} PRIVATE ${SANITIZE_FLAGS})
endfunction()

include(extern/movies.cmake)
include(extern/pictures.cmake)
if(JIBOLBA_AURORA)
  include(src/shell/start/start.cmake)
  if(APPLE AND NOT IOS)
    include(src/shell/macos/app.cmake)
  endif()
endif()
include(tests/functions/functions.cmake)

jibolba_program(level_run tests/levels/level_run.cpp tests/levels/input.cpp tests/levels/exits.cpp tests/levels/state.cpp tests/levels/views.cpp tests/levels/report_once.cpp tests/levels/probes.cpp tests/data/disc_chunks.cpp)
if(JIBOLBA_SANITIZE STREQUAL "memory")
  target_link_options(level_run PRIVATE -Wl,--wrap=__msan_warning_with_origin)
endif()
include(tests/scripts/scripts.cmake)
include(tests/state/state.cmake)
include(tests/aurora/places.cmake)
include(tests/input/input.cmake)
target_sources(level_run PRIVATE tests/actors/save_records.cpp)
jibolba_program(tape_run tests/tape/tape_run.cpp)
include(tests/saves/saves.cmake)
jibolba_program(voice_test tests/sound/voice_test.cpp)
jibolba_program(tape_test tests/tape/tape_test.cpp)
jibolba_program(disc_run tests/disc/disc_run.cpp)
jibolba_program(thread_test tests/threads/thread_test.cpp)
jibolba_program(heap_test tests/heap/heap_test.cpp)
jibolba_program(task_run tests/threads/task_run.cpp)
jibolba_program(menu_run tests/menus/menu_run.cpp)
target_compile_options(menu_run PRIVATE -fno-sized-deallocation)    # it deletes objects of the game, whose heap has the plain delete only
jibolba_program(creatures_test tests/creatures/creatures_test.cpp)
jibolba_program(card_test tests/saves/card_test.cpp)
jibolba_program(save_run tests/saves/save_run.cpp tests/levels/input.cpp tests/levels/exits.cpp tests/levels/state.cpp)
jibolba_program(chunk_damage tests/data/chunk_damage.cpp tests/data/disc_chunks.cpp)
if(JIBOLBA_AURORA)
  jibolba_program(start_test tests/start/start_test.cpp)
  target_link_libraries(start_test PRIVATE start)
endif()
include(tests/routes/routes.cmake)
include(tests/movies/movies.cmake)     # behind the programs that can show movies
