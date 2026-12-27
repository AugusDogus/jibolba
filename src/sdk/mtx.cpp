// The functions of the matrix library that the game calls, with the rounding steps of the console's versions. Angles are in degrees.
#include "game/functions.h"
#include "clib/game_libc.h"

static float Cotangent(float fovY) { return 1.0f / Game__Tanf(0.5f * fovY * 0.017453293f); }

extern "C" {
// The inverse of the left 3 x 3 part of a 3 x 4 matrix, transposed, for normals. The last column becomes 0. A matrix without an inverse leaves `to` as it is.
// The console starts from an estimate of 1 / determinant and refines it once, so its last digits may differ.
void PSMTXInvXpose(void* from, void* to)
{
    const float (*m)[4] = (const float (*)[4])from;
    float cofactors[3][3];
    for (int r = 0; r < 3; r++) {
        const float* a = m[(r + 1) % 3];
        const float* b = m[(r + 2) % 3];
        for (int c = 0; c < 3; c++) {
            int d = (c + 1) % 3, e = (c + 2) % 3;
            cofactors[r][c] = a[d] * b[e] - a[e] * b[d];
        }
    }
    float determinant = m[0][0] * cofactors[0][0] + m[1][0] * cofactors[1][0] + m[2][0] * cofactors[2][0];
    if (determinant == 0.0f) return;
    float scale = 1.0f / determinant;
    float (*out)[4] = (float (*)[4])to;
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) out[r][c] = cofactors[r][c] * scale;
        out[r][3] = 0.0f;
    }
}

// 4 x 4, for column vectors; depths from -1 (near) to 0 (far).
void C_MTXPerspective(float* to, float fovY, float aspect, float nearZ, float farZ)
{
    float cotangent = Cotangent(fovY), scale = 1.0f / (farZ - nearZ);
    const float m[16] = {
        cotangent / aspect, 0, 0, 0,
        0, cotangent, 0, 0,
        0, 0, -nearZ * scale, scale * -(farZ * nearZ),
        0, 0, -1, 0,
    };
    memcpy(to, m, sizeof(m));
}

void C_MTXOrtho(void* to, float top, float bottom, float left, float right, float nearZ, float farZ)
{
    float x = 1.0f / (right - left), y = 1.0f / (top - bottom), z = 1.0f / (farZ - nearZ);
    const float m[16] = {
        2.0f * x, 0, 0, x * -(right + left),
        0, 2.0f * y, 0, y * -(top + bottom),
        0, 0, -z, -farZ * z,
        0, 0, 0, 1,
    };
    memcpy(to, m, sizeof(m));
}

// 3 x 4: from the space of a light to the coordinates of the texture that it throws.
void C_MTXLightPerspective(void* to, float fovY, float aspect, float scaleS, float scaleT, float transS, float transT)
{
    float cotangent = Cotangent(fovY);
    const float m[12] = {
        scaleS * (cotangent / aspect), 0, -transS, 0,
        0, cotangent * scaleT, -transT, 0,
        0, 0, -1, 0,
    };
    memcpy(to, m, sizeof(m));
}
}
