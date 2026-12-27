# movie_test: the movies without the game, and against the console's library (tests/movies/check.sh). Built when it is asked for.
jibolba_program(movie_test tests/movies/movie_test.cpp)
target_link_libraries(movie_test PRIVATE movie_decoder console_program)
set_target_properties(movie_test PROPERTIES EXCLUDE_FROM_ALL TRUE)

# The programs with the option --movies (tests/movies/show_movies.h).
foreach(program tape_run tape_run_logged picture_run place_run route_run)
  if(TARGET ${program})
    target_link_libraries(${program} PRIVATE movie_decoder)
  endif()
endforeach()
