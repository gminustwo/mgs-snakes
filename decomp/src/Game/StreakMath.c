#include "Game/StreakMath.h"
#include "Engine/Matrix.h"
#include "Sdk/MTX.h"

/* Small functions that the effects behind this file share: random numbers, points and directions. */

s32 RandomWhole(s32 low, s32 high) {
    u32 number = (u32)Random() >> 8;
    s32 count = high - low + 1;

    return low + (s32)number % count;
}

f32 RandomTimes(s32 low, s32 high, f32 scale) {
    u32 number = (u32)Random() >> 8;
    s32 count = high - low + 1;

    return scale * (low + (s32)number % count);
}

static f32 VecSize(const Vec4* v) {
    return PSVECMag(v);
}

f32 VecApart(const Vec4* a, const Vec4* b) {
    Vec4 way;

    PSVEC4Subtract(a, b, &way);
    return VecSize(&way);
}

void VecMix(Vec4* to, const Vec4* from, const Vec4* goal, f32 part) {
    to->x = goal->x * part + from->x * (1.0f - part);
    to->y = goal->y * part + from->y * (1.0f - part);
    to->z = goal->z * part + from->z * (1.0f - part);
}

void VecAcross(Vec4* to, const Vec4* from, const Vec4* goal, const Vec4* eye, f32 length) {
    Vec4 way;
    Vec4 other;

    PSVEC4Subtract(from, eye, &way);
    PSVEC4Subtract(from, goal, &other);
    fn_7F1156FC(&way, &way, &other);
    other.x = way.x * way.x + way.y * way.y + way.z * way.z;
    other.y = sqrtf(other.x);
    other.z = length / other.y;
    PSVECScale(&way, to, other.z);
    to->w = 1.0f;
}

void VecTurnYZ(Vec4* v, f32 angle) {
    f32 c = cosf(angle);
    f32 s = sinf(angle);

    v->z = v->z * c - v->y * s;
    v->y = v->z * s + v->y * c;     /* the new z already: the game's mistake */
}

void VecTurnYX(Vec4* v, f32 angle) {
    f32 c = cosf(angle);
    f32 s = sinf(angle);

    v->x = v->x * c - v->y * s;
    v->y = v->x * s + v->y * c;     /* here too */
}

void VecsScatter(Vec4* to, const Vec4* way, s32 spread, u16 count, f32 length) {
    Vec4 start;
    s32 i;

    start = *way;
    start.w = 1.0f;
    for (i = 0; i < count; i++, to++) {
        *to = start;
        VecNormalize(to, to);
        VecTurnYZ(to, 3.1415927f * RandomTimes(-spread, spread, 0.1f) / 180.0f);
        VecTurnYX(to, 3.1415927f * RandomTimes(-spread, spread, 0.1f) / 180.0f);
        PSVECScale(to, to, length);
        to->w = 1.0f;
    }
}

void VecAlong(Vec4* to, const Vec4* from, const Vec4* way, f32 length) {
    Vec4 step;

    VecNormalize(way, &step);
    PSVECScale(&step, &step, length);
    PSVEC4Add(from, &step, to);
    to->w = 1.0f;
}

void VecTowards(Vec4* to, const Vec4* goal, const Vec4* from, f32 length) {
    PSVEC4Subtract(goal, from, to);
    VecNormalize(to, to);
    PSVECScale(to, to, length);
    PSVEC4Add(from, to, to);
    to->w = 1.0f;
}

void ColorToFloats(f32* to, u32 color, s32 kind) {
    switch ((u8)kind) {
    case 0:
    case 2:
        to[0] = (color & 0xFF000000) >> 24;
        to[1] = (color & 0xFF0000) >> 16;
        to[2] = (color & 0xFF00) >> 8;
        to[3] = color & 0xFF;
        break;
    case 1:
    case 3:
        to[0] = (color & 0xFF000000) >> 24;
        to[1] = (color & 0xFF0000) >> 16;
        to[2] = (color & 0xFF00) >> 8;
        break;
    }
}
