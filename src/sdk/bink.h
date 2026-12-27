#pragma once
// The movies behind the game's calls of the Bink library. When a picture is due is counted in retraces, and the sound in ticks, so both go on together, and
// neither the decoder nor the speed of the computer changes the course of the game.
#include "movies/decoder.h"
#include <string>

// Without a decoder, as at the start, a movie is over as soon as it begins, and the game goes on behind it. Also for a player who wants no movies.
void Movies__Use(MovieDecoderMaker decoder);
// From now on a movie without a decoder is a black picture of the same length: a tape that was recorded with movies then gives the same run.
void Movies__KeepTime();

struct MovieProgress {              // of the open movie, for tests and messages
    std::string path;               // empty: none is open
    int frame, frames;              // the frame that was decoded last, from 1 on
    int soundPairs;                 // so many of 32,000 a second were asked for since the first frame
    int soundMissing;               // pairs of them that were not decoded yet, or for which the track has no more sound
    int damaged;                    // frames that could not be decoded; the picture before stays
};
MovieProgress Movies__Progress();
