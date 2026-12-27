# The game with its controllers but without pictures. SDL is the one that Aurora was given.
if(JIBOLBA_AURORA)
  jibolba_program(input_test tests/input/input_test.cpp tests/disc/silent_voices.cpp src/shell/input.cpp src/shell/input_touch.cpp src/shell/game_input.cpp)
  target_link_libraries(input_test PRIVATE ${AURORA_SDL3_TARGET})
endif()
