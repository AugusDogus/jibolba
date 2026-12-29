// The picture in between (port/between.h) for programs that draw nothing: it is always off, so the game makes none of these calls.
#include "null_call.h"
#include "port/between.h"

extern "C" { __attribute__((weak)) int gBetweenOn; }

NULL_FUNCTIONS_BEGIN
void Between__BeginView(const void* key, const float* worldToView, int isCamera) { NULL_CALL(key, worldToView, isCamera); }
void Between__EndView() { NULL_CALL(); }
void Between__Turned(float degrees, float distance) { NULL_CALL(degrees, distance); }
void Between__Place(const void* thing, const float* toWorld) { NULL_CALL(thing, toWorld); }
void Between__PlaceOnScreen() { NULL_CALL(); }
void Between__ModelLoaded(const float* toView) { NULL_CALL(toView); }
void Between__Bones(const float* bones, int stride, int count, const float* joints, int jointStride, const float* environment) { NULL_CALL(bones, stride, count, joints, jointStride, environment); }
void Between__ArraySet(int kind) { NULL_CALL(kind); }
void Between__Vertices(const void* buffer, const void* data, int count, int stride) { NULL_CALL(buffer, data, count, stride); }
void Between__Quad(const void* key, const float* corners) { NULL_CALL(key, corners); }
void Between__Item(const void* item, const void* parent, const float* toParent, const float* parentToScreen, const float* pivot, const float* size, float width, float height) { NULL_CALL(item, parent, toParent, parentToScreen, pivot, size, width, height); }
void Between__ItemReads(const void* item, const char* text) { NULL_CALL(item, text); }
void Between__ItemGone(const void* item) { NULL_CALL(item); }
void Between__OnScreen(int id, const void* item, const float* shadow, const float* corners) { NULL_CALL(id, item, shadow, corners); }
int Between__HalfwayOnScreen(int id, float* corners) { NULL_CALL(id, corners); return 0; }
void Between__ScreenQuad(int id, const float* corners, const float* halfway) { NULL_CALL(id, corners, halfway); }
void Between__Stream(const float* positions, int count) { NULL_CALL(positions, count); }
void Between__TextureLoaded(const void* thing, int layer, const float* matrix) { NULL_CALL(thing, layer, matrix); }
void Between__BeginProjector(const void* key, const float* worldToTexture) { NULL_CALL(key, worldToTexture); }
void Between__ProjectorLoaded(const void* thing, const float* toWorld) { NULL_CALL(thing, toWorld); }
void Between__LightLoaded(int turnsOnly) { NULL_CALL(turnsOnly); }
void Between__BeginSkip() { NULL_CALL(); }
void Between__EndSkip() { NULL_CALL(); }
NULL_FUNCTIONS_END
