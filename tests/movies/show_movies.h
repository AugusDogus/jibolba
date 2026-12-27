#pragma once
// The movies in the programs that play a tape. Without a word about them there are none, as in the reference, and the title starts none by itself.
//   --movies decoded    shows them
//   --movies blank      without the decoder, black pictures of the same length: has to be the same run as with it
//   --movies skipped    without the decoder, as a player sees it: each movie is over at once
#include "sdk/bink.h"
#include "sdk/dvd.h"
#include "sdk/vi.h"
#include <stdio.h>
#include <string>

inline bool gShowMovies;

inline bool ShowMovies__Set(const std::string& how)
{
    gShowMovies = true;
    if (how == "decoded") Movies__Use(MovieDecoder__Find());
    else if (how == "blank") Movies__KeepTime();
    else return how == "skipped";
    return true;
}

// OUT/movies.tsv: a line for each movie that is over: its first retrace, the one behind its last, its path, the last frame, all frames, damaged frames.
inline void ShowMovies__Write(const std::string& out)
{
    static FILE* file;
    static MovieProgress last;
    static long long start;
    if (!gShowMovies) return;
    if (!file) {
        file = fopen((out + "/movies.tsv").c_str(), "w");
        if (!file) return;
        fputs("start\tend\tmovie\tframe\tframes\tdamaged\n", file);
        fflush(file);
    }
    MovieProgress now = Movies__Progress();
    if (now.path != last.path || now.frame < last.frame) {
        if (!last.path.empty()) fprintf(file, "%lld\t%lld\t%s\t%d\t%d\t%d\n", start, gRetraces, last.path.c_str(), last.frame, last.frames, last.damaged);
        fflush(file);
        start = gRetraces;
    }
    last = now;
}
