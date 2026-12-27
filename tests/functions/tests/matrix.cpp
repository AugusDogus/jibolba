// Matrices, quaternions, and views made of them (src/game/math, src/game/camera).
#include "case.h"

namespace {
// Not only rotations: scaled, sheared, now and then singular.
Mtx33 Any33(Case& t)
{
    Mtx33 m = t.Turn();
    if (t.Chance(2)) for (int i = 0; i < 9; i++) m.m[i] = t.Range(-3, 3);
    if (t.Chance(16)) for (int i = 0; i < 3; i++) m.m[3 + i] = m.m[i];
    return m;
}
Mtx44 Any44(Case& t)
{
    Mtx44 m = t.Place(200);
    if (t.Chance(2)) for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) m.m[i][k] = t.Range(-3, 3);
    return m;
}
Quat* AnyQuat(Case& t)
{
    Quat q = t.Rotation();
    if (t.Chance(4)) { float s = t.Range(0, 5); q.Set(q.x * s, q.y * s, q.z * s, q.w * s); }
    return t.Put(q);
}
}

TEST(Matrix3)
{
    Mtx33* m = t.Put(Any33(t));
    Mtx33* out = t.New<Mtx33>();
    CALL(Matrix3__Invert, m, out);
    CALL(Matrix3__Transpose, m, out);
    Vec3f* angles = t.New<Vec3f>();
    Mtx33* turn = t.Put(t.Turn());
    CALL(Matrix3__ToEulerAngles, turn, angles);
    F32* f = t.New<F32>(6);
    CALL(Matrix3__Decompose, m, out, f, f + 1, f + 2, f + 3, f + 4, f + 5);
    CALL(Matrix3__Orthonormalize, m);
}
TEST(Matrix4)
{
    Mtx44* m = t.Put(Any44(t));
    Mtx44* out = t.New<Mtx44>();
    CALL(Matrix__Invert, m, out);
    CALL(Matrix__InvertAffine, m, out);
    Mtx44* place = t.Put(t.Place(200));
    CALL(Matrix__InvertOrthonormal, place, out);
    CALL(Matrix__ToEulerAngles, place, t.New<Vec3f>());
    F32* f = t.New<F32>(6);
    CALL(Matrix__Decompose, m, t.New<Mtx33>(), t.New<Vec3f>(), f, f + 1, f + 2, f + 3, f + 4, f + 5);
    int count = t.Int(0, 5);
    Vec3f* in = t.New<Vec3f>(5);
    t.Fill(in, 100, 0, 5);
    CALL(Matrix__TransformPoints, m, in, t.New<Vec3f>(5), count);
    CALL(Matrix__RotateVectors, m, in, t.New<Vec3f>(5), count);
}
TEST(MatrixDirection)
{
    Vec3f v = t.Vector(20);
    int row = t.Int(0, 2), second = (row + t.Int(1, 2)) % 3, axis = t.Int(0, 2);
    CALL(Matrix3__FromDirection, t.New<Mtx33>(), t.Put(v), row, second, axis);
    CALL(Matrix3__FromUnitDirection, t.New<Mtx33>(), t.Put(t.Unit()), row, second, axis);
    CALL(Matrix__FromDirection, t.New<Mtx44>(), t.Put(v), row, second, axis);
    CALL(Matrix__FromUnitDirection, t.New<Mtx44>(), t.Put(t.Unit()), row, second, axis);
}
TEST(MatrixView)
{
    Vec3f *eye = t.Put(t.Vector(200)), *at = t.Put(t.Vector(200)), *up = t.Put(t.Unit());
    CALL(Matrix__LookAt, eye, at, up, t.New<Mtx44>());
    CALL(Mtx44__LookAt, eye, at, up, t.New<Mtx44>());
    Mtx33 r = t.Turn();
    Vec3f *right = t.Put(Vec3f(r.m[0], r.m[1], r.m[2])), *above = t.Put(Vec3f(r.m[3], r.m[4], r.m[5])), *back = t.Put(Vec3f(r.m[6], r.m[7], r.m[8]));
    CALL(Mtx44__ViewTranslation, right, above, back, eye, t.New<Vec3f>());
    CALL(Mtx44__SetView, right, above, back, eye, t.New<Mtx44>());
    CALL(Mtx44__SetAxes, right, above, back, eye, t.New<Mtx44>());
    CALL(Mtx33__LookAlong, t.New<Mtx33>(), t.Put(t.Unit()));
    CALL(Mtx33__LookAlongUp, t.New<Mtx33>(), t.Unit(), t.Unit());
}
TEST(Quaternions)
{
    Quat *a = AnyQuat(t), *b = AnyQuat(t), *out = t.New<Quat>();
    CALL(Quat__Multiply, a, b, out);
    CALL(Quat__Normalize, AnyQuat(t));
    CALL(Quat__SetIdentity, out);
    CALL(Quat__FromEulerDegrees, out, t.Range(-360, 360), t.Range(-360, 360), t.Range(-360, 360));
    CALL(Quat__FromAxisAngle, t.Put(t.Unit()), out, t.Range(-7, 7));
    CALL(Quat__FromMatrix, t.Put(t.Place(200)), out);
    CALL(Quat__ToMatrix, AnyQuat(t), t.New<Mtx44>());
    CALL(Vec3__RotateAboutAxis, t.Range(-7, 7), t.Vector(50), t.Unit());
}
TEST(QuaternionsBetween)
{
    Quat *a = t.Put(t.Rotation()), *b = t.Chance(8) ? t.Put(*a) : t.Put(t.Rotation()), *out = t.New<Quat>();
    float s = t.Range(0, 1);
    CALL(Quat__LerpShortest, a, b, s, out);
    CALL(Quat__Lerp, a, b, s, out);
    CALL(Quat__SlerpShortest, a, b, s, out);
    CALL(Quat__Slerp, a, b, s, out);
}
