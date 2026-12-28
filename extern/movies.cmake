# The decoder of the movies: FFmpeg's libavcodec with nothing but Bink, as shared libraries of 1.2 MB that a player may replace. CMakeLists.txt includes this.
#   JIBOLBA_MOVIES=ON       builds the release named here, once for all builds of this user and each system (half a minute; needs sh and make)
#   JIBOLBA_MOVIES=system   takes the libavcodec of the system, found by pkg-config, for packages of a Linux distribution
#   JIBOLBA_MOVIES=OFF      no decoder: the game leaves its movies out
# A program that shows movies links with movie_decoder and calls Movies__Use(MovieDecoder__Find()).
set(JIBOLBA_MOVIES ON CACHE STRING "ON: FFmpeg's Bink decoder, built from source; system: the libavcodec of the system; OFF: no movies")
set(FFMPEG_VERSION 9.0.3)
set(FFMPEG_SHA256 ca9648b3add91f598ae8fecdddc18d8e58adc210efff22fd14a3ed39664aa7da)
set(movies ${JIBOLBA_MOVIES})
if(movies AND JIBOLBA_SANITIZE STREQUAL "memory")
  set(movies OFF)       # MemorySanitizer knows nothing of what a library writes that was not built with it
endif()

if(movies STREQUAL "system")
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavcodec libavutil)
  set(ffmpeg PkgConfig::FFMPEG)
elseif(movies)
  # FFmpeg's own names for the system
  if(ANDROID)
    set(system android)
  elseif(WIN32)
    set(system mingw64)
  else()
    string(TOLOWER ${CMAKE_SYSTEM_NAME} system)
  endif()
  set(compiler ${CMAKE_C_COMPILER})
  if(CMAKE_C_COMPILER_TARGET)
    string(APPEND compiler " --target=${CMAKE_C_COMPILER_TARGET}")
  endif()
  if(CMAKE_SYSROOT)
    string(APPEND compiler " --sysroot=${CMAKE_SYSROOT}")
  endif()
  set(processor ${CMAKE_SYSTEM_PROCESSOR})
  if(CMAKE_OSX_ARCHITECTURES)       # on a Mac this says what is built, and CMAKE_SYSTEM_PROCESSOR what builds it
    set(processor ${CMAKE_OSX_ARCHITECTURES})
    string(APPEND compiler " -arch ${processor}")
  endif()
  if(CMAKE_OSX_DEPLOYMENT_TARGET)
    string(APPEND compiler " -mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}")
  endif()
  string(APPEND compiler " ${CMAKE_C_FLAGS_INIT}")
  string(REPLACE " -fPIE" "" compiler "${compiler}")        # that is for programs
  string(STRIP "${compiler}" compiler)
  set(options --cc=${compiler} --ar=${CMAKE_AR} --ranlib=${CMAKE_RANLIB} --target-os=${system} --arch=${processor})
  if(WIN32 AND CMAKE_C_COMPILER MATCHES "^(.*-)(clang|gcc|cc)(\\.exe)?$")
    list(APPEND options --cross-prefix=${CMAKE_MATCH_1})       # nm and dlltool make the import library
  endif()
  if(CMAKE_CROSSCOMPILING OR NOT processor STREQUAL CMAKE_SYSTEM_PROCESSOR)
    list(APPEND options --enable-cross-compile)
  endif()
  # The clones have the wrappers of zig at different places.
  string(REPLACE "${CMAKE_SOURCE_DIR}" "" key "${options}")
  file(SHA256 ${CMAKE_CURRENT_LIST_DIR}/build_ffmpeg.sh script)
  set(JIBOLBA_DEPENDENCY_KEY "${key} ${script}")
  jibolba_dependency(ffmpeg https://ffmpeg.org/releases/ffmpeg-${FFMPEG_VERSION}.tar.xz SHA256=${FFMPEG_SHA256} ffmpeg_dir
    sh ${CMAKE_CURRENT_LIST_DIR}/build_ffmpeg.sh ${options})
  unset(JIBOLBA_DEPENDENCY_KEY)
  foreach(library avutil avcodec)
    file(GLOB file ${ffmpeg_dir}/built/bin/${library}*.dll ${ffmpeg_dir}/built/lib/lib${library}.so ${ffmpeg_dir}/built/lib/lib${library}.dylib)
    add_library(ffmpeg_${library} SHARED IMPORTED GLOBAL)
    set_target_properties(ffmpeg_${library} PROPERTIES IMPORTED_LOCATION "${file}" IMPORTED_IMPLIB "${ffmpeg_dir}/built/lib/lib${library}.dll.a"
      INTERFACE_INCLUDE_DIRECTORIES ${ffmpeg_dir}/built/include)
    if(WIN32)
      file(COPY ${file} DESTINATION ${CMAKE_BINARY_DIR})      # beside the programs, where Windows looks for it
    endif()
  endforeach()
  set(ffmpeg ffmpeg_avcodec ffmpeg_avutil)
  # What a package puts beside the program, under the names by which it looks for them.
  file(GLOB JIBOLBA_MOVIE_LIBRARIES ${ffmpeg_dir}/built/bin/*.dll ${ffmpeg_dir}/built/lib/lib*.so.?? ${ffmpeg_dir}/built/lib/lib*.??.dylib)
endif()

if(ffmpeg)
  add_library(movie_decoder STATIC src/movies/decoder_ffmpeg.cpp)
  target_link_libraries(movie_decoder PRIVATE ${ffmpeg})
else()
  add_library(movie_decoder STATIC src/movies/decoder_none.cpp)
endif()
target_include_directories(movie_decoder PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_compile_options(movie_decoder PRIVATE -std=gnu++20 ${COMMON_FLAGS} ${BUILD_FLAGS} ${SANITIZE_FLAGS} -fno-exceptions ${RTTI_FLAG} -w)
