# function_run: single functions of the game against the console's program, which the interpreter of the older app runs.
add_library(console_program OBJECT tests/functions/console.cpp tests/functions/interpreter/ppc.cpp tests/functions/interpreter/guest_mem.cpp tests/functions/interpreter/dol.cpp)
target_include_directories(console_program PRIVATE ${CMAKE_SOURCE_DIR})
target_compile_options(console_program PRIVATE -std=gnu++20 -O2 -g1 -fsigned-char -fwrapv -fno-strict-aliasing -ffp-contract=off -frounding-math -w)
file(GLOB function_tests CONFIGURE_DEPENDS tests/functions/tests/*.cpp)
add_library(function_tests OBJECT tests/functions/function_run.cpp tests/functions/case.cpp tests/functions/load_level.cpp ${function_tests})
target_link_libraries(function_tests PRIVATE port)
target_include_directories(function_tests PRIVATE ${CMAKE_SOURCE_DIR}/tests/functions)
target_compile_options(function_tests PRIVATE -fno-access-control)
jibolba_program(function_run)
target_link_libraries(function_run PRIVATE function_tests console_program)
# Built when it is asked for (tools/check functions): a renamed member of a class only has to be followed here, it stops nobody else.
set_target_properties(console_program function_tests function_run PROPERTIES EXCLUDE_FROM_ALL TRUE)
