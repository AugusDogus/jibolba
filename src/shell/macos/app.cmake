# The target app: Jibolba.app in the build folder, for the processor that this build is for. Nothing of the disc is in it: the player shows it his own image.
#   cmake --build build/native/opt --target app
# It is signed for the computer that made it only (codesign -s -). To give it to others one needs a certificate of Apple's.
set(JIBOLBA_IDENTIFIER io.github.jibolba CACHE STRING "How macOS tells this program from others")
set(JIBOLBA_VERSION 0.1.0 CACHE STRING "Version shown by the Finder")
set(contents ${CMAKE_BINARY_DIR}/Jibolba.app/Contents)
configure_file(${CMAKE_SOURCE_DIR}/src/shell/macos/Info.plist.in ${CMAKE_BINARY_DIR}/gen/Info.plist @ONLY)
add_custom_target(app
  COMMAND ${CMAKE_COMMAND} -E rm -rf ${CMAKE_BINARY_DIR}/Jibolba.app
  COMMAND ${CMAKE_COMMAND} -E make_directory ${contents}/MacOS ${contents}/Resources
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_BINARY_DIR}/gen/Info.plist ${contents}
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/LICENSE ${CMAKE_SOURCE_DIR}/THIRD_PARTY.md ${contents}/Resources
  COMMAND strip -S -o ${contents}/MacOS/Jibolba $<TARGET_FILE:jibolba>      # without what a debugger needs; the names of functions stay for the log
  COMMAND codesign --force --sign - ${CMAKE_BINARY_DIR}/Jibolba.app
  DEPENDS jibolba VERBATIM)
