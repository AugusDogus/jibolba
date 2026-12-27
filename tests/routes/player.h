#pragma once
// What the driver of a route knows of the game while it runs. It only looks and never changes anything.
#include "math/vec.h"
#include <stdio.h>
#include <string>

class CActor;
struct PlayerView {
    bool there;             // a level runs and has a player
    bool control;           // the player's controls work: no cutscene, no message, no fade to another level
    int level;              // LevelId
    Vec3f pos, vel;
    float yaw, health;
    int mode, state;        // AvatarModeId; AvatarRoamStateId if the mode is ROAM, otherwise 0
    int guise, hand;        // AvatarItem
    float juju;
    bool ground;
};
PlayerView Player__Look();
bool Player__InScene();
std::string Player__Text(const PlayerView& p);
const char* Player__LevelName(int level);
// The stick that moves him to this direction of the world, seen from the camera; the length is 1 for the whole way.
void Player__Stick(float x, float z, float length, signed char* stickX, signed char* stickY);
// NAME is the name of one actor, *NAME that of a kind of them (CSimple::name).
bool Player__HasName(CActor* actor, const char* name);
CActor* Player__FindActor(const char* name);        // the first actor of that name, 0 if there is none
// The enemies of this name (or "all") within 40 units that live: the sum of their health, and the nearest one. An actor without health counts as 1.
struct FoeView { float health, away; CActor* nearest; int state; };
FoeView Player__Foes(const char* name);
