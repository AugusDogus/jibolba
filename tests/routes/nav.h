#pragma once
// A map of the ground that he can stand on, and how far each place is from a goal, by walking, climbing, jumping and falling. It is made by rays through the
// level in a process of its own, so the game does not notice. It does not know what carries him or closes the way later: it only says where to try first.
#include "math/vec.h"
#include <string>

struct NavArea { float x0, z0, x1, z1; };
// Around both places with this margin. False if there is no ground at `from` or `to`, or no way.
bool Nav__Make(const Vec3f& from, const Vec3f& to, float radius, float margin);
void Nav__Forget();
bool Nav__There();
float Nav__Away(const Vec3f& at);                   // the length of the way, a jump counts more than its length; very long if there is none
// Where to go from here: a place on the way about `ahead` further on, but not behind the next jump. If the jump is what comes next, `jump` says so and `to` is where it lands.
struct NavStep { Vec3f to; bool jump; float before; };     // before: how far it still is to where the jump begins
bool Nav__Next(const Vec3f& at, float ahead, NavStep& step);
bool Nav__Ground(float x, float y, float z);         // is there ground a little above or below this place? True where no map was made
// FILE: "x z y slope surface" for each piece of ground and "way x y z" from `from` to the goal of Nav__Make, if that was done.
void Nav__Write(const std::string& path, const Vec3f& from);
