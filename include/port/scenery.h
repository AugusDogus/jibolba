#pragma once
// Omit a range of whole batches, or replace only selected skin batches
// with their state commands. Null entries keep the original geometry.
struct Model;
struct HostBatch;
struct GxReplacement {
    unsigned first, end;
    const HostBatch* state;
};
extern "C" GxReplacement Gx__PlaceModel(const Model* model, const float* world, float alpha, bool fog);
