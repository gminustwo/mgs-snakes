#include "Engine/Math.h"
#include "Engine/Vector.h"
#include "Engine/Matrix.h"
#include "Engine/Transform.h"

/* As the original has them: the last digits are off. */
#define kPi 3.1415937f
#define kTwoPi (2.0f * kPi)


/* -2048 up to 2047 */
static void WrapAngle(s16* angle) {
    *angle &= 0xFFF;
    if (*angle >= 0x800) {
        *angle -= 0x1000;
    }
}

void AnglesToRadians(Vec4* to, const Angles* from) {
    Angles angles = *from;

    WrapAngle(&angles.x);
    WrapAngle(&angles.y);
    WrapAngle(&angles.z);
    to->x = kTwoPi * angles.x / 4096.0f;
    to->y = kTwoPi * angles.y / 4096.0f;
    to->z = kTwoPi * angles.z / 4096.0f;
    to->w = 0.0f;
}

void IntsToFloats(const s32* from, f32* to, s32 count) {
    while (--count >= 0) {
        *to++ = *from++;
    }
}

void FloatsToInts(const f32* from, s32* to, s32 count) {
    while (--count >= 0) {
        *to++ = *from++;
    }
}

void MatrixGetPlace(const Matrix* matrix, Vec4* to) {
    to->x = matrix->mRow[3].x;
    to->y = matrix->mRow[3].y;
    to->z = matrix->mRow[3].z;
}

void MatrixSetPlace(const Vec4* from, Matrix* matrix) {
    matrix->mRow[3].x = from->x;
    matrix->mRow[3].y = from->y;
    matrix->mRow[3].z = from->z;
}

s32 ShortsLength(s16* from) {
    Vec4 v;

    v.x = from[0];
    v.y = from[1];
    v.z = from[2];
    v.w = 0.0f;
    return sqrtf(PSVECDotProduct(&v, &v));
}

s32 IntsLength(s32* from) {
    Vec4 v;

    v.x = from[0];
    v.y = from[1];
    v.z = from[2];
    v.w = 0.0f;
    return sqrtf(PSVECDotProduct(&v, &v));
}

f32 VecLength(Vec4* from) {
    Vec4 v = *from;
    f32 square;

    v.w = 0.0f;
    square = PSVECDotProduct(&v, &v);
    return square == 0.0f ? 0.0f : sqrtf(square);
}

f32 VecDistance(const Vec4* a, const Vec4* b) {
    Vec4 way;

    PSVEC4Subtract(a, b, &way);
    return VecLength(&way);
}

void ShortsSubtract(const s16* a, const s16* b, s16* to) {
    to[0] = a[0] - b[0];
    to[1] = a[1] - b[1];
    to[2] = a[2] - b[2];
}

void IntsSubtract(const s32* a, const s32* b, s32* to) {
    to[0] = a[0] - b[0];
    to[1] = a[1] - b[1];
    to[2] = a[2] - b[2];
}

void VecSubtract(const Vec4* a, const Vec4* b, Vec4* to) {
    PSVEC4Subtract(a, b, to);
}

void VecSetLength(const Vec4* from, Vec4* to, f32 before, f32 length) {
    Vec4 direction;

    VecNormalize(from, &direction);
    PSVEC4Scale(&direction, to, length);
}

s16 VecYaw(const Vec4* v) {
    f32 angle = Atan2F(v->x, v->z);

    return (s32)(2048.0f * angle / kPi + 0.5f) & 0xFFF;
}

s16 VecPitch(Vec4* v) {
    Vec4 side;
    f32 x, z;

    side.x = v->y;
    x = v->x * v->x;
    z = v->z * v->z;
    side.z = SqrtAbs(x + z);
    return -VecYaw(&side);
}

s16 YawTo(const Vec4* from, const Vec4* to) {
    Vec4 way;

    PSVEC4Subtract(to, from, &way);
    return VecYaw(&way);
}

void VecToAngles(Vec4* v, Angles* to) {
    to->y = VecYaw(v);
    to->x = VecPitch(v);
    to->z = 0;
}

void AnglesToVec(const Angles* angles, s32 length, Vec4* to) {
    Matrix matrix;
    Vec4 radians;

    AnglesToRadians(&radians, angles);
    PSMTX44Identity(&matrix);
    MatrixTurnX(&matrix, &matrix, radians.x);
    MatrixTurnY(&matrix, &matrix, radians.y);
    to->x = length * matrix.mRow[2].x;
    to->y = length * matrix.mRow[2].y;
    to->z = length * matrix.mRow[2].z;
}

s32 AngleFromTo(s32 from, s32 to) {
    return (to - from) & 0xFFF;
}

s32 AngleWay(s32 from, s32 to) {
    s32 way = (to - from) & 0xFFF;

    return way <= 0x800 ? way : way - 0x1000;
}

s32 AngleBetween(s32 a, s32 b) {
    s32 way = (b - a) & 0xFFF;

    return way <= 0x800 ? way : 0x1000 - way;
}

void PointAt(Vec4* to, Vec4* place, Angles* angles, f32 x, f32 y, f32 z) {
    to->x = x;
    to->y = y;
    to->z = z;
    TransformMake(place, angles);
    TransformPoints(to, to, 1);
}

void ShortsToFloats(const s16* from, f32* to) {
    ShortToFloat(&from[0], &to[0]);
    ShortToFloat(&from[1], &to[1]);
    ShortToFloat(&from[2], &to[2]);
    ShortToFloat(&from[3], &to[3]);
}

void FloatsToShorts(const f32* from, s16* to) {
    FloatToShort(&from[0], &to[0]);
    FloatToShort(&from[1], &to[1]);
    FloatToShort(&from[2], &to[2]);
    FloatToShort(&from[3], &to[3]);
}

void VecAdd(const Vec4* a, const Vec4* b, Vec4* to) {
    PSVEC4Add(a, b, to);
}

void ShortsAdd(const s16* a, const s16* b, s16* to) {
    to[0] = a[0] + b[0];
    to[1] = a[1] + b[1];
    to[2] = a[2] + b[2];
}
