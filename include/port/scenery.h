#pragma once
// Shared by the game and the renderer. A merged landscape can contain
// several props. Only omit display lists in [first, end), never their state.
struct Model;
struct GxReplacement { unsigned first, end; };
extern "C" GxReplacement Gx__PlaceModel(const Model* model, const float* world, float alpha, bool fog);
