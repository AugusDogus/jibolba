// The functions of the console's matrix library that the game calls (src/sdk/mtx.cpp).
#include "case.h"

TEST(LibraryMatrix)
{
    F32* m = t.New<F32>(12);
    t.Fill(m, t.Chance(2) ? 3 : 200, 0, 12);
    CALL(PSMTXInvXpose, m, t.New<F32>(12));
    float fov = t.Range(5, 170), aspect = t.Range(0.5f, 2), nearZ = t.Range(0.1f, 5), farZ = nearZ + t.Range(1, 500);
    CALL(C_MTXPerspective, t.New<F32>(16), fov, aspect, nearZ, farZ);
    CALL(C_MTXLightPerspective, t.New<F32>(12), fov, aspect, t.Range(-1, 1), t.Range(-1, 1), t.Range(-1, 1), t.Range(-1, 1));
    float top = t.Range(-5, 5), left = t.Range(-5, 5);
    CALL(C_MTXOrtho, t.New<F32>(16), top, top + t.Range(0.5f, 3), left, left + t.Range(0.5f, 3), nearZ, farZ);
}
