# The target app: Jibolba.app in the build folder, for the processor that this build is for. Nothing of the disc is in it: the player shows it his own image.
#   cmake --build build/native/opt --target app
# tools/package_macos.sh makes one app of two, for both processors, and packs it for others. The signature has no name in it (codesign -s -), so macOS asks the player
# before the first start. Without the question one needs a certificate of Apple's.
set(JIBOLBA_IDENTIFIER io.github.augusdogus.jibolba)      # how macOS tells this program from others; the player's folders do not depend on it (platform_macos.cpp)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/VERSION)
file(STRINGS ${CMAKE_SOURCE_DIR}/VERSION JIBOLBA_VERSION LIMIT_COUNT 1)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(contents ${CMAKE_BINARY_DIR}/Jibolba.app/Contents)
# FFmpeg's libraries lie in the folder where the program looks for them, so that a player can replace them (LGPL). The place where they were built, which the
# linker has noted too, is taken out: with it nobody would see on this computer that one is missing. A signature covers those of the libraries, so theirs come first.
set(movie_files)
if(JIBOLBA_MOVIE_LIBRARIES)
  list(TRANSFORM JIBOLBA_MOVIE_LIBRARIES REPLACE ".*/" "${contents}/Frameworks/" OUTPUT_VARIABLE copies)
  set(movie_files
    COMMAND ${CMAKE_COMMAND} -E make_directory ${contents}/Frameworks
    COMMAND ${CMAKE_COMMAND} -E copy ${JIBOLBA_MOVIE_LIBRARIES} ${contents}/Frameworks
    COMMAND install_name_tool -delete_rpath ${ffmpeg_dir}/built/lib ${contents}/MacOS/Jibolba
    COMMAND codesign --force --sign - ${copies})
endif()
configure_file(${CMAKE_SOURCE_DIR}/src/shell/macos/Info.plist.in ${CMAKE_BINARY_DIR}/gen/Info.plist @ONLY)
add_custom_target(app
  COMMAND ${CMAKE_COMMAND} -E rm -rf ${CMAKE_BINARY_DIR}/Jibolba.app
  COMMAND ${CMAKE_COMMAND} -E make_directory ${contents}/MacOS ${contents}/Resources/licences
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_BINARY_DIR}/gen/Info.plist ${contents}
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/assets/icon.icns ${contents}/Resources/Jibolba.icns
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tools/package_licences.py ${CMAKE_BINARY_DIR} ${contents}/Resources/licences
  COMMAND ${CMAKE_COMMAND} -E $<IF:$<BOOL:${JIBOLBA_PIPELINES}>,copy,true> ${CMAKE_BINARY_DIR}/initial_pipeline_cache.db ${contents}/Resources
  COMMAND strip -S -o ${contents}/MacOS/Jibolba $<TARGET_FILE:jibolba>      # without what a debugger needs; the names of functions stay for the log
  ${movie_files}
  COMMAND codesign --force --sign - ${CMAKE_BINARY_DIR}/Jibolba.app
  DEPENDS jibolba VERBATIM)
