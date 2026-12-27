#pragma once
// The fog of a scene in the terms of GXSetFog, always linear. farZ is not the one of the projection. start == end: there is none.
// By itself, because src/sdk/gx_*.cpp cannot include port/sdk.h: Aurora declares the same functions in its own way.
struct GxSceneFog { float start, end, nearZ, farZ, color[3]; };
