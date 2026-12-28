# src/shell: the window, the pace and what else a player's program has around the game, with the headers of SDL and Aurora and without those of the game.
# main.cpp and game_*.cpp are the other way round and are compiled with the program.
file(GLOB shell_sources CONFIGURE_DEPENDS src/shell/*.cpp)
file(GLOB shell_game_sources CONFIGURE_DEPENDS src/shell/game_*.cpp)
list(REMOVE_ITEM shell_sources ${CMAKE_SOURCE_DIR}/src/shell/main.cpp ${shell_game_sources})
add_library(shell STATIC ${shell_sources})
target_link_libraries(shell PUBLIC gx_main)
# The icon, as numbers for window.cpp.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS assets/icon.ico)
file(READ assets/icon.ico icon HEX)
string(REGEX REPLACE "(..)" "0x\\1," icon "${icon}")
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/gen/icon.inc CONTENT "${icon}\n" @ONLY)
target_include_directories(shell PRIVATE ${CMAKE_BINARY_DIR}/gen)

jibolba_picture_program(jibolba src/shell/main.cpp ${shell_game_sources})
set_target_properties(jibolba PROPERTIES WIN32_EXECUTABLE ON)      # no console window behind the game
target_link_libraries(jibolba PRIVATE shell start movie_decoder gx_main ${AURORA_LIBRARIES} null_sdk)
# Shared libraries may lie beside the program, on a Mac in the folder for them (extern/movies.cmake).
if(APPLE)
  set_target_properties(jibolba PROPERTIES BUILD_RPATH @executable_path/../Frameworks)
elseif(NOT WIN32)
  set_target_properties(jibolba PROPERTIES BUILD_RPATH $ORIGIN)
endif()
if(WIN32)
  enable_language(RC)
  target_sources(jibolba PRIVATE src/shell/windows/jibolba.rc)
  file(STRINGS VERSION version)
  string(REPLACE "." "," version "${version}")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS VERSION)
  set_source_files_properties(src/shell/windows/jibolba.rc PROPERTIES OBJECT_DEPENDS ${CMAKE_SOURCE_DIR}/assets/icon.ico COMPILE_OPTIONS "-DJIBOLBA_VERSION=${version},0")
endif()
