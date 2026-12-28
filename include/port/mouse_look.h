// The mouse as a second way to look around, beside the C stick (src/game/camera/mouse_look.cpp). The console does not have it.
#ifndef PORT_MOUSE_LOOK_H
#define PORT_MOUSE_LOOK_H
#if __GNUC__ >= 3
#include "port/types.h"
class FollowCamera;
class CCameraMgr;
struct Mtx44;

// How far a player has turned the view since the last reading of the controllers, 65536 for a full turn; right and up are positive.
struct PadLook { S16 right, up; };

extern "C" {
// From sdk/pad.cpp. For each controller: what has come together since the last call. Called once for each picture, when the game takes over the controllers.
void Pad__TakeLooks();
extern S32 gPadLooks[4][2];                     // that sum, right and up

void MouseLook__Update();                       // before the actors move, so that they go by the new view
float MouseLook__Right(int player);             // in this picture, in radians; 0 while he may not look around
float MouseLook__Up(int player);
int MouseLook__TurnsView(int player);           // whether a movement of his mouse would do so where he is now, or behind the cutscene that runs
// For the follow camera
int MouseLook__Holds(const FollowCamera* camera);
void MouseLook__ComputeMatrix(FollowCamera* camera, Mtx44* out);
void MouseLook__TurnView(const CCameraMgr* cameras, Mtx44* view);      // for the cameras of scripts, when they have made their view
void MouseLook__OnReset(FollowCamera* camera);
void MouseLook__TellBetween(const Mtx44* view);  // before the scene with this camera is drawn: how far the mouse has turned it (port/between.h)
}
#endif
#endif
