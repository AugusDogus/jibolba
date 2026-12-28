# Programs that draw. CMakeLists.txt includes this behind jibolba_program.
if(JIBOLBA_AURORA)
  add_subdirectory(extern)
  # src/sdk/gx_*.cpp include Aurora's headers. Those have other declarations for the names of the console's libraries than the game, so no header of the game is here.
  file(GLOB aurora_sources CONFIGURE_DEPENDS src/sdk/gx_*.cpp)
  add_library(gx_main STATIC ${aurora_sources})
  target_include_directories(gx_main PUBLIC ${CMAKE_SOURCE_DIR}/src)
  target_compile_options(gx_main PUBLIC -std=gnu++20 ${COMMON_FLAGS} ${BUILD_FLAGS} ${SANITIZE_FLAGS} -fno-exceptions ${RTTI_FLAG} -w)
  set(AURORA_LIBRARIES aurora::gd aurora::gx aurora::vi aurora::os aurora::core)
  target_link_libraries(gx_main PUBLIC ${AURORA_LIBRARIES})
  if(APPLE)
    # Apple's linker looks for one name after the other in all archives, and a stub that has come with another one of its file is good enough for it. Then the
    # file here that has the real function is never read. So all files of gx_main go into the program.
    target_link_options(gx_main INTERFACE "LINKER:-force_load,$<TARGET_FILE:gx_main>")
  endif()
  target_link_libraries(aurora_gx INTERFACE $<LINK_ONLY:gx_main>)      # extern/CMakeLists.txt lets Aurora call functions of gx_main.cpp, gx_arrays.cpp and gx_lighting.cpp
  if(JIBOLBA_PIPELINES)
    add_dependencies(gx_main pipelines)     # whatever draws has the list beside it
  endif()

  # jibolba_picture_program(NAME source...): the whole game with Aurora. Aurora's libraries are named here once more so that they stand before the stubs.
  function(jibolba_picture_program name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE port game_units game_glue console_libc gx_main ${AURORA_LIBRARIES} null_sdk)
    target_link_options(${name} PRIVATE ${SANITIZE_FLAGS})
  endfunction()

  foreach(name empty_picture play_pictures)
    add_executable(${name} tests/aurora/${name}.cpp)
    target_link_libraries(${name} PRIVATE gx_main)
    target_link_options(${name} PRIVATE ${SANITIZE_FLAGS})
  endforeach()
  # What the player holds, for the hints of the game, without a window
  set(input_sources src/shell/input.cpp src/shell/input_touch.cpp src/shell/game_input.cpp src/shell/game_hints.cpp)
  jibolba_picture_program(picture_run tests/aurora/picture_run.cpp ${input_sources})
  target_include_directories(picture_run PRIVATE src/sdk)
  jibolba_picture_program(options_run tests/options/options_run.cpp ${input_sources})
  include(src/shell/shell.cmake)
endif()
