# The script log: the game's units once more, with a few files replaced by copies that call the log (hooks.py). Not part of the normal build:
#   cmake --build build/native/opt --target script_run
set(SCRIPT_HOOKS ${CMAKE_BINARY_DIR}/gen/script_hooks)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/hooks.py)
find_package(Python3 COMPONENTS Interpreter)
if(NOT Python3_FOUND)
  message(STATUS "Without Python 3 the target script_run is not there.")
  return()
endif()
execute_process(COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/hooks.py ${TAK2_DIR} ${CMAKE_SOURCE_DIR} ${SCRIPT_HOOKS}
  OUTPUT_VARIABLE hooked OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE failed)
string(REPLACE "\n" ";" hooked "${hooked}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${hooked})
if(failed)      # everything else can be built
  message(WARNING "The target script_run is not there: see the line of hooks.py above.")
  return()
endif()

add_library(game_units_logged OBJECT EXCLUDE_FROM_ALL ${sources})
target_include_directories(game_units_logged PRIVATE ${SCRIPT_HOOKS} src/libc/instead ${CMAKE_SOURCE_DIR} ${TAK2_INCLUDES})
get_target_property(definitions game_units COMPILE_DEFINITIONS)
get_target_property(options game_units COMPILE_OPTIONS)
target_compile_definitions(game_units_logged PRIVATE ${definitions})
target_compile_options(game_units_logged PRIVATE ${options})

# Linked like level_run, but for the units and for the threads.
add_executable(script_run EXCLUDE_FROM_ALL tests/scripts/script_run.cpp tests/scripts/script_log.cpp tests/scripts/silent_voices.cpp tests/scripts/call_counts.cpp
  ${SCRIPT_HOOKS}/sdk/os_thread.cpp "$<FILTER:$<TARGET_OBJECTS:port>,EXCLUDE,os_thread>")
foreach(property INCLUDE_DIRECTORIES COMPILE_DEFINITIONS COMPILE_OPTIONS)
  get_target_property(value port ${property})
  set_property(TARGET script_run PROPERTY ${property} "${value}")
endforeach()
target_include_directories(script_run PRIVATE src/sdk)
get_target_property(libraries level_run LINK_LIBRARIES)
list(REMOVE_ITEM libraries port)
list(TRANSFORM libraries REPLACE "^game_units$" game_units_logged)
target_link_libraries(script_run PRIVATE ${libraries})
target_link_options(script_run PRIVATE ${SANITIZE_FLAGS})
