# The comparison of the memory with the reference. It stands on the same copies of the game's units as the script log (tests/scripts/scripts.cmake).
#   cmake --build build/native/san_logged --target state_run          tests/state/check.sh does it
if(NOT TARGET script_run)
  return()
endif()
add_executable(state_run EXCLUDE_FROM_ALL tests/state/state_run.cpp tests/state/state_compare.cpp tests/state/state_table.cpp)
get_target_property(from script_run SOURCES)
list(REMOVE_ITEM from tests/scripts/script_run.cpp)
target_sources(state_run PRIVATE ${from})
foreach(property INCLUDE_DIRECTORIES COMPILE_DEFINITIONS COMPILE_OPTIONS LINK_LIBRARIES LINK_OPTIONS)
  get_target_property(value script_run ${property})
  set_property(TARGET state_run PROPERTY ${property} "${value}")
endforeach()
# The comparison looks at all memory, so the sanitizers must not stop it; it asks them itself what may be read.
set_source_files_properties(tests/state/state_compare.cpp tests/state/state_table.cpp PROPERTIES COMPILE_OPTIONS "-fno-sanitize=all;-O2;-fno-builtin")
