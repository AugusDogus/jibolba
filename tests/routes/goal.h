#pragma once
// Something that shall become true in the game.
#include "player.h"
#include <string>
#include <vector>

struct Goal {
    enum Kind { kNear, kLevel, kMode, kNotMode, kGuise, kHand, kGone, kThere, kData, kJuju, kMoved, kControl, kAbove, kItem, kScene, kPlace, kAt, kBeaten } kind;
    Vec3f at;               // kNear, kMoved (the actor's place then)
    float radius, height;   // kNear: on the ground plan, and up and down; he has to stand, swim or ride there, not hang
    int number, state;      // kLevel, kMode, kGuise, kHand, kItem
    char name[64];          // an actor, or "name key" of the persistent data
    float value;
    char other[64];         // kPlace: the other actor
};
// GOAL is one of
//   near X Y Z RADIUS [HEIGHT]   level NAME    mode NUMBER[.STATE]    notmode NUMBER[.STATE]    guise ITEM    hand ITEM    item ITEM AMOUNT    juju AMOUNT
//   gone ACTOR    there ACTOR    moved ACTOR DISTANCE    close ACTOR ACTOR DISTANCE    at ACTOR X Z RADIUS    data NAME VALUE    above Y    control    scene
// It reads its words from words[i] on and moves i behind them. False if they are none.
bool Goal__Parse(const std::vector<std::string>& words, size_t& i, Goal& goal);
bool Goal__Reached(const Goal& goal, const PlayerView& p);
