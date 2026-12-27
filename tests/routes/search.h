#pragma once
// Finds a way to a goal by trying: the program divides itself (fork), so that each way goes on from any place that another one has reached.
#include "goal.h"
#include "keys.h"

struct SearchOptions {
    int jobs = 6;               // how many try at the same time
    double seconds = 60;        // of the clock on the wall
    float grid = 2.0f;          // places within one cell of this size count as the same
    int shortest = 12, longest = 70;    // retraces of one try
    std::string moves = "nnnnrjdtu";    // letters: n along the way of the map, r run, j jump, d double jump, t run to the target, u use (X), b hit, B hit again and again, y throw, Y throw or D hit in a jump, l run fast, w wait, g glide, G glide to the target, s any stick;
                                        // with `beat`, all at the nearest enemy: e hit, q throw, c charged blow, x lightning, k attack after a double jump, a away from it
    bool hasTarget = false;
    Vec3f target;               // places near it are tried first
    float margin = 30.0f;       // of the map around him and the target (nav.h), 0 for none: then only the straight distance counts
    float up = 1.0f;            // how much a difference in height counts
    int most = 100000;          // no way longer than this, in retraces
    unsigned seed = 1;
    float leastHealth = 0.0f;   // ways on which he has less are dropped
    bool stay = false;          // ways into another mode of the player are dropped
    float partial = 0.0f;       // > 0: if the goal is not reached, the way to the nearest place will do if it is so much nearer
    bool falls = false;         // ways on which he falls to his death and is put back are kept
    std::vector<Goal> never;    // ways on which one of these is reached are dropped
    std::string beat;           // these enemies (player.h): places count as nearer the less health they have left and the more he has
    bool survive = false;       // nothing to reach but time: later places with more health count as nearer
    std::string crashes;        // folder for the input of ways that ended the program
};
// From inside the driver's `play`. Gives the input that reaches the goal, for the driver to play now. False if there was none in the time.
bool Search__Find(const Goal& goal, const SearchOptions& options, std::vector<Keys>& way);
