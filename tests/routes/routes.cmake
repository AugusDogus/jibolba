# The driver that plays the levels to their end. It divides itself into processes (fork), so it is for Unix; what it finds are tapes, which every system plays.
if(UNIX)
  jibolba_program(route_run tests/routes/route_run.cpp tests/routes/driver.cpp tests/routes/goal.cpp tests/routes/keys.cpp tests/routes/level_list.cpp
    tests/routes/nav.cpp tests/routes/player.cpp tests/routes/search.cpp)
endif()
