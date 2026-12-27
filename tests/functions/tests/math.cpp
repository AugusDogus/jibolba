// Numbers: roots of polynomials, systems of equations, ballistic paths, random numbers, noise, the hash (src/game/math).
#include "case.h"
#include "math/perlin_noise.h"
#include "math/root_function.h"

TEST(Polynomials)
{
    // The equation of the trampoline, x^4 - (u^2 + h^2) x^2 + 2 w h x - w^2, or a product of up to four roots.
    // Not every polynomial: when the search ends in infinity, MathUtil__FactorPolynomial never returns.
    int degree = 4;
    F32 *a = t.New<F32>(8), *factors = t.New<F32>(16), *work = t.New<F32>(20);
    if (t.Chance(2)) {
        float u = t.Range(0.5f, 8), h = t.Range(0.1f, 8), w = t.Range(0.1f, 20);
        a[4] = 1; a[3] = 0; a[2] = -u * u - h * h; a[1] = 2 * w * h; a[0] = -w * w;
    } else {
        degree = t.Int(1, 4);
        a[0] = 1;
        for (int n = 0; n < degree; n++) {
            float root = t.Range(-4, 4);
            for (int i = n + 1; i > 0; i--) a[i] = a[i - 1] - a[i] * root;
            a[0] *= -root;
        }
    }
    F32* b = t.New<F32>(8);
    memcpy(b, a, 8 * sizeof(F32));
    CALL(MathUtil__FactorPolynomial, degree, a, factors, work, 100, 0.0f, 0.0f, 0.005f, 0.005f);
    CALL(MathUtil__SolvePolynomial, degree, b, factors, work, 0.0f, 0.0f, 100, 0.005f, 0.005f);
    CALL(MathUtil__SolveQuadratic, t.Range(-5, 5), t.Range(-5, 5), t.New<F32>(), t.New<F32>(), t.Int(0, 1));
}
TEST(LinearSystems)
{
    int n = t.Int(1, 5);
    F32 *matrix = t.New<F32>(15), *values = t.New<F32>(5);
    for (int i = 0, at = 0; i < n; i++)
        for (int k = i; k < n; k++) matrix[at++] = i == k ? t.Range(3, 9) : t.Range(-2, 2);
    t.Fill(values, 5, 0, 5);
    F32 *again = t.New<F32>(15), *valuesAgain = t.New<F32>(5);
    memcpy(again, matrix, 15 * sizeof(F32));
    memcpy(valuesAgain, values, 5 * sizeof(F32));
    if (CALL(MathUtil__FactorSymmetricMatrix, matrix, n, 0.001f)) CALL(MathUtil__SolveFactoredSystem, matrix, values, n);
    CALL(MathUtil__SolveSymmetricSystem, again, valuesAgain, n, 0.001f);

    F32 *a = t.New<F32>(25), *work = t.New<F32>(5);
    t.Fill(a, 4, 0, 25);
    F32* b = t.New<F32>(25);
    memcpy(b, a, 25 * sizeof(F32));
    S32 *order = t.New<S32>(5), *swaps = t.New<S32>();
    if (CALL(MathUtil__FactorMatrix, a, order, swaps, work, n, 0.01f)) CALL(MathUtil__SolveFactoredMatrix, a, order, values, work, n);
    CALL(MathUtil__SolveLinearSystem, b, valuesAgain, order, work, n, 0.01f);
}
TEST(BallisticPaths)
{
    BallisticPath* path = t.New<BallisticPath>();
    Vec3f *from = t.Put(t.Vector(20)), *to = t.Put(t.Vector(20)), *vel = t.Put(t.Vector(25));
    float gravity = t.Range(-30, -5);
    int rising = t.Int(0, 1);
    switch (t.Int(0, 3)) {
    case 0: CALL(MathUtil__StartBallisticPath, path, from, vel, gravity); break;
    case 1: CALL(MathUtil__StartBallisticPathTo, path, from, to, vel, t.Int(0, 2), rising, gravity); break;
    case 2: CALL(MathUtil__StartBallisticPathWithRise, path, from, to, vel, gravity, rising); break;
    case 3: CALL(MathUtil__StartBallisticPathWithSpeed, path, from, to, vel, t.Int(0, 1), rising, gravity); break;
    }
    if (!path->active) return;
    Vec3f* pos = t.Put(*from);
    if (t.Chance(4)) vel->x += 1;
    for (int i = 0; i < 4; i++) {
        float dt = t.Range(0, 0.6f);
        CALL(MathUtil__AdvanceBallisticPath, path, pos, vel, t.Chance(2) ? 0.0f : t.Range(0, 1), dt);
        CALL(MathUtil__AdvanceBallisticPathTime, path, dt);
    }
}
TEST(BallisticHeights)
{
    float y0 = t.Range(-20, 20), y1 = t.Range(-20, 20), gravity = t.Range(-30, -5);
    CALL(MathUtil__YVelocityToReachHeight, y0, y1, gravity);
    CALL(MathUtil__BallisticTimeToHeight, y0, y1, t.Range(-20, 30), gravity);
    CALL(MathUtil__OffsetPointXZByAngle, t.Range(-400, 400), t.Range(0, 50), t.Put(t.Vector(100)), t.New<Vec3f>());
}
TEST(RandomNumbers)
{
    S32* seed = t.Put((S32)t.Bits());
    for (int i = 0; i < 3; i++) {
        CALL(Rand__Next, seed);
        CALL(Rand__IntInclusive, seed, t.Int(0, 1000));
        CALL(Rand__RangeInt, seed, t.Int(-50, 50), t.Int(-50, 50));
        CALL(Rand__FloatInclusive, seed);
        CALL(Rand__FloatMax, seed, t.Range(-10, 10));
        CALL(RandRange, seed, t.Range(-10, 10), t.Range(-10, 10));
        CALL(Rand__Float, seed);
    }
}
TEST(Noise)
{
    PerlinNoise* noise = t.New<PerlinNoise>();
    memcpy((void*)noise, (void*)&gPerlinNoise, sizeof *noise);
    CALL(PerlinNoise__Noise1, noise, t.Range(-200, 200));
    CALL(PerlinNoise__Noise2, noise, t.Range(-200, 200), t.Range(-200, 200));
    float period = t.Range(1, 60);
    CALL(PerlinNoise__TileableNoise1, noise, t.Range(0, period), period);
}
TEST(HashOfBytes)
{
    int size = t.Int(0, 40);
    U8* bytes = t.New<U8>(40);
    t.Fill(bytes, 0, 255, 40);
    CALL(Hash__Buffer32, bytes, size, t.Chance(2) ? 0 : t.Bits());
}
