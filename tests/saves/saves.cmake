# tape_run_logged: tape_run with the logged units of the game (tests/scripts/scripts.cmake), for reference.sh. Not part of the normal build:
#   cmake --build build/native/opt --target tape_run_logged
if(NOT TARGET script_run)
  return()
endif()
add_executable(tape_run_logged EXCLUDE_FROM_ALL tests/tape/tape_run.cpp tests/scripts/script_log.cpp tests/scripts/old_memory.cpp $<TARGET_OBJECTS:port>)
foreach(property INCLUDE_DIRECTORIES COMPILE_DEFINITIONS COMPILE_OPTIONS)
  get_target_property(value script_run ${property})
  set_property(TARGET tape_run_logged PROPERTY ${property} "${value}")
endforeach()
target_compile_definitions(tape_run_logged PRIVATE WITH_SCRIPT_LOG)
target_link_options(tape_run_logged PRIVATE ${SANITIZE_FLAGS})
get_target_property(libraries script_run LINK_LIBRARIES)
target_link_libraries(tape_run_logged PRIVATE ${libraries})
