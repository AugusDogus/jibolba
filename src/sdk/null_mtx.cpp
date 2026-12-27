// MTX: the matrices stay as they are.
#include "null_call.h"

NULL_FUNCTIONS_BEGIN
void PSMTXInvXpose(void* m, void* to) { NULL_CALL(m, to); }
void C_MTXLightPerspective(void* to, float fovY, float aspect, float scaleS, float scaleT, float transS, float transT) { NULL_CALL(to, fovY, aspect, scaleS, scaleT, transS, transT); }
void C_MTXPerspective(float* to, float fovY, float aspect, float nearZ, float farZ) { NULL_CALL(to, fovY, aspect, nearZ, farZ); }
void C_MTXOrtho(void* to, float top, float bottom, float left, float right, float nearZ, float farZ) { NULL_CALL(to, top, bottom, left, right, nearZ, farZ); }
NULL_FUNCTIONS_END
