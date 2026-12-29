#ifndef ENGINE_MATH_H
#define ENGINE_MATH_H

#include "types.h"

typedef struct Vec {
    f32 x, y, z;
} Vec;

typedef struct Vec4 {
    f32 x, y, z, w;
} Vec4;

/* 4096 is a full turn. */
typedef struct Angles {
    s16 x, y, z, w;
} Angles;
CHECK_SIZEOF(Angles, 8);

/* Row vectors: the last row is where it is. */
typedef struct Matrix {
    Vec4 mRow[4];
} Matrix;
CHECK_SIZEOF(Matrix, 0x40);

s32 RandomSigned(s32 range);        /* 7F02A56C */
s32 RandomUnsigned(s32 range);      /* 7F02A538  the range is a power of two */
s32 AngleCos(s32 angle);            /* 7F02A5A8  4096 is a full turn, and the result's 1 */
s32 AngleSin(s32 angle);            /* 7F02A62C */
s32 YawOf(s32 x, s32 z);            /* 7F02A6B0  the angle of a direction, 4096 is a full turn. Pitches too: (y, distance) */

typedef struct Ints4 {
    s32 x, y, z, w;
} Ints4;
extern Ints4 lbl_7F493210;          /* 0, 0, 0, 0 */

/* A Vec4 set to 0 with whole numbers. */
#define VEC4_CLEAR(v) \
    ((Ints4*)&(v))->x = ((Ints4*)&(v))->y = ((Ints4*)&(v))->z = ((Ints4*)&(v))->w = 0

/* 9.8 m/s2 in millimeters per frame, per frame */
#define kGravity (-9800.0f / 3600.0f)

extern Vec4 lbl_7F493220;           /* 0, 0, 0, 1 */
extern Angles gNoAngles;            /* 7F493208  0, 0, 0 */

extern u32 gRandom;                 /* one for the whole game */

INLINE s32 Random(void) {
    gRandom = gRandom * 0x5D588B65 + 1;
    return gRandom;
}

/* 0 up to 1 */
INLINE f32 Random01(void) {
    return (f32)(u32)Random() / 4294967296.0f;
}

/* -1 up to 1 */
INLINE f32 RandomBothWays(void) {
    return (f32)(u32)Random() / 2147483648.0f - 1.0f;
}

/* The same with a number of the caller's own instead of the game's. */
INLINE s32 RandomNext(s32* state) {
    return *state = *state * 0x5D588B65 + 1;
}

INLINE f32 RandomNext01(s32* state) {
    return (f32)(u32)RandomNext(state) / 4294967296.0f;
}

INLINE f32 RandomNextBothWays(s32* state) {
    return (f32)(u32)RandomNext(state) / 2147483648.0f - 1.0f;
}

INLINE s32 Max(s32 a, s32 b) {
    return a < b ? b : a;
}

INLINE f32 AbsF(f32 x) {
    s32 bits = *(s32*)&x & 0x7FFFFFFF;

    return *(f32*)&bits;
}

INLINE f32 ClampBetween(f32 x, f32 most, f32 least) {
    x = x < most ? x : most;
    return x > least ? x : least;
}

/* A float of 16 bits: 5 for the exponent, 10 for the rest. */
INLINE f32 HalfToFloat(u16 half) {
    u32 sign, exponent, bits;

    exponent = half & 0x7C00;
    sign = (half & 0x8000) << 16;
    if (exponent != 0) {
        exponent += 119 << 10;
        exponent <<= 13;
    }
    bits = sign | exponent | (half & 0x3FF) << 13;
    return *(f32*)&bits;
}

/* From the compiler's math.h: one copy of each serves the whole module. */
f32 sinf(f32 x);                    /* 7F008330  Engine/SinF.c */
f32 cosf(f32 x);                    /* 7F00FAF4  Game/Mist.c */
f32 atanf(f32 x);                   /* 7F02A748  Game/Tank.c */
f64 sqrt(f64 x);                    /* 7F02A76C  Game/Tank.c */
f32 sqrtf(f32 x);                   /* 7F00F5B8  Game/Mist.c */
f32 acosf(f32 x);                   /* 7F113B44 */
f32 powf(f32 x, f32 y);             /* 7F17D320  Engine/AsinF.c */
f32 asinf(f32 x);                   /* 7F17D2FC  Engine/AsinF.c */
f32 SqrtAbs(f32 x);                 /* 80006668  clears the sign first */
f32 Atan2F(f32 y, f32 x);           /* 7F0172FC */
f64 atan(f64 x);
f64 fn_7F030A40(f64 x);             /* fabs  Game/TankTracks.c */
f32 fabsf(f32 x);                   /* 7F28D130  Game/SnakePose.c */
s32 fn_80011520(s32 x);             /* abs */

/* A sine of any angle: brought to within a quarter of a turn first. Unlike the other functions here the copies stand before their first
 * caller, so it was a static function of each file. */
INLINE f32 SinFolded(f32 angle) {
    while (angle > 3.1415927f) {
        angle -= 2.0f * 3.1415927f;
    }
    while (angle < -3.1415927f) {
        angle += 2.0f * 3.1415927f;
    }
    if (angle > 1.5707964f) {
        angle = 3.1415927f - angle;
    }
    if (angle < -1.5707964f) {
        angle = -3.1415927f - angle;
    }
    return sinf(angle);
}

/* An s32 by its two halves, with the registers that load integers. */
INLINE f32 IntToFloat(const register s32* from) {
#ifdef __MWERKS__
    register f32 low, high;

    asm {
        psq_l low, 2(from), 1, 3
        psq_l high, 0(from), 1, 6
        fadds high, high, low
    }
    return high;
#else
    return (f32)(*from >> 16) * 65536.0f + (f32)(*from & 0xFFFF);
#endif
}

INLINE void IntsToFloat(const s32* from, f32* to) {
    *to = IntToFloat(from);
}

INLINE void IntsToVec4(const s32* from, Vec4* to) {
    IntsToFloat(&from[0], &to->x);
    IntsToFloat(&from[1], &to->y);
    IntsToFloat(&from[2], &to->z);
    IntsToFloat(&from[3], &to->w);
}

/* the same with the result first */
INLINE void Vec4FromInts(Vec4* to, const s32* from) {
    IntsToFloat(&from[0], &to->x);
    IntsToFloat(&from[1], &to->y);
    IntsToFloat(&from[2], &to->z);
    IntsToFloat(&from[3], &to->w);
}

/* s16 to float and back. What doesn't fit becomes the largest there is. */
INLINE f32 LoadShort(const register s16* from) {
#ifdef __MWERKS__
    register f32 value;

    asm {
        psq_l value, 0(from), 1, 5
    }
    return value;
#else
    return *from;
#endif
}

INLINE void ShortToFloat(const s16* from, f32* to) {
    *to = LoadShort(from);
}

INLINE s16 ToShort(register f32 value) {
#ifdef __MWERKS__
    s16 result;
    register s16* to = &result;

    asm {
        psq_st value, 0(to), 1, 5
    }
    return result;
#else
    if (!(value > -32768.0f)) {
        return -32768;
    }
    if (value >= 32767.0f) {
        return 32767;
    }
    return (s16)value;
#endif
}

INLINE void FloatToShort(const f32* from, s16* to) {
    *to = ToShort(*from);
}

/* Four of them. Engine/Vector.c has the same two for the whole module, FloatsToShorts and ShortsToFloats. */
INLINE void PlaceToShorts(const f32* from, s16* to) {
    FloatToShort(&from[0], &to[0]);
    FloatToShort(&from[1], &to[1]);
    FloatToShort(&from[2], &to[2]);
    FloatToShort(&from[3], &to[3]);
}

INLINE void ShortsToPlace(const s16* from, f32* to) {
    ShortToFloat(&from[0], &to[0]);
    ShortToFloat(&from[1], &to[1]);
    ShortToFloat(&from[2], &to[2]);
    ShortToFloat(&from[3], &to[3]);
}

/* 4096 a turn to radians, from -pi up to pi */
INLINE f32 TurnToRadians(s32 angle) {
    return 2.0f * 3.1415927f / 4096.0f * ((s16)((angle & 0xFFFF) << 4) >> 4);
}

INLINE void FloatToInt(const f32* from, s32* to) {
    *to = (s32)*from;
}

INLINE void Vec4ToInts(s32* to, const f32* from) {
    FloatToInt(&from[0], &to[0]);
    FloatToInt(&from[1], &to[1]);
    FloatToInt(&from[2], &to[2]);
    FloatToInt(&from[3], &to[3]);
}

/* where a matrix is. Engine/Vector.c has the same for the whole module, MatrixGetPlace. */
INLINE void MatrixPlace(const Matrix* matrix, Vec4* to) {
    to->x = matrix->mRow[3].x;
    to->y = matrix->mRow[3].y;
    to->z = matrix->mRow[3].z;
}

/* moves a matrix by a vector */
INLINE void MatrixMove(Matrix* matrix, const Vec* by) {
    f32* at = (f32*)matrix;

    at[12] += by->x;
    at[13] += by->y;
    at[14] += by->z;
}

#endif
