# Programs that draw. CMakeLists.txt includes this behind jibolba_program.
if(JIBOLBA_AURORA)
  add_subdirectory(extern)
  # src/sdk/gx_*.cpp include Aurora's headers. Those have other declarations for the names of the console's libraries than the game, so no header of the game is here.
  file(GLOB aurora_sources CONFIGURE_DEPENDS src/sdk/gx_*.cpp)
  add_library(gx_main STATIC ${aurora_sources})
  # The art is bundled, no Blender installation or additional data files at run time.
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(scenery ${CMAKE_BINARY_DIR}/gen/scenery.inc)
  add_custom_command(OUTPUT ${scenery}
    COMMAND ${Python3_EXECUTABLE} tools/baku/pack.py embed assets/scenery.mesh ${scenery}
    DEPENDS tools/baku/pack.py assets/scenery.mesh WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
  set(brushes ${CMAKE_BINARY_DIR}/gen/brushes.inc)
  add_custom_command(OUTPUT ${brushes}
    COMMAND ${Python3_EXECUTABLE} tools/brushes.py embed assets/brushes.tiles ${brushes}
    DEPENDS tools/brushes.py assets/brushes.tiles WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
  target_sources(gx_main PRIVATE ${scenery} ${brushes})
  target_link_libraries(gx_main PRIVATE enlarger)
  target_include_directories(gx_main PRIVATE ${CMAKE_BINARY_DIR}/gen)
  # These files read the game's model and texture records, without Aurora's headers.
  set_source_files_properties(src/sdk/gx_scenery.cpp src/sdk/gx_props.cpp src/sdk/gx_ground.cpp src/sdk/gx_lookout.cpp src/sdk/gx_paint.cpp src/sdk/gx_sun.cpp src/sdk/gx_water.cpp src/sdk/gx_curve.cpp src/sdk/gx_banks.cpp
    PROPERTIES INCLUDE_DIRECTORIES ${CMAKE_SOURCE_DIR}/include)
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
  # Texture and mesh fixtures need neither a disc nor a graphics device.
  add_executable(remaster_test EXCLUDE_FROM_ALL tests/aurora/remaster_test.cpp src/sdk/gx_props.cpp src/sdk/gx_finish.cpp src/sdk/gx_paint.cpp src/sdk/gx_curve.cpp src/sdk/gx_banks.cpp src/sdk/gx_water.cpp src/sdk/gx_ground.cpp ${brushes})
  target_include_directories(remaster_test PRIVATE src src/sdk include ${CMAKE_BINARY_DIR}/gen)
  target_compile_options(remaster_test PRIVATE -std=gnu++20 ${COMMON_FLAGS} ${BUILD_FLAGS} ${SANITIZE_FLAGS} -fno-exceptions ${RTTI_FLAG} -w)
  target_link_libraries(remaster_test PRIVATE enlarger $<$<PLATFORM_ID:Linux>:pthread>)
  target_link_options(remaster_test PRIVATE ${SANITIZE_FLAGS})
  include(src/shell/shell.cmake)
endif()
