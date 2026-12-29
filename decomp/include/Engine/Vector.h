#ifndef ENGINE_VECTOR_H
#define ENGINE_VECTOR_H

#include "Engine/Math.h"

/* Arithmetic with vectors and angles. Where a Vec4 is given, only x, y and z count. */

void AnglesToRadians(Vec4* to, const Angles* angles);                   /* 7F3CC2B0  each within half a turn */
void IntsToFloats(const s32* from, f32* to, s32 count);                 /* 7F3CC398 */
void FloatsToInts(const f32* from, s32* to, s32 count);                 /* 7F3CC3E0 */
void MatrixGetPlace(const Matrix* matrix, Vec4* to);                    /* 7F3CC414  the last row */
void MatrixSetPlace(const Vec4* from, Matrix* matrix);                  /* 7F3CC430 */
s32 ShortsLength(s16* v);                                         /* 7F3CC44C  of three */
s32 IntsLength(s32* v);                                           /* 7F3CC4F0 */
f32 VecLength(Vec4* v);                                           /* 7F3CC594 */
f32 VecDistance(const Vec4* a, const Vec4* b);                          /* 7F3CC608 */
void ShortsSubtract(const s16* a, const s16* b, s16* to);               /* 7F3CC634  a - b, three of them */
void IntsSubtract(const s32* a, const s32* b, s32* to);                 /* 7F3CC668 */
void VecSubtract(const Vec4* a, const Vec4* b, Vec4* to);               /* 7F3CC69C */
void VecSetLength(const Vec4* from, Vec4* to, f32 before, f32 length);  /* 7F3CC6BC  before isn't used */
s16 VecYaw(const Vec4* v);                                              /* 7F3CC708  0 is z, 1024 is x */
s16 VecPitch(Vec4* v);                                            /* 7F3CC764  up is negative */
s16 YawTo(const Vec4* from, const Vec4* to);                            /* 7F3CC7B4 */
void VecToAngles(Vec4* v, Angles* to);                            /* 7F3CC7EC */
void AnglesToVec(const Angles* angles, s32 length, Vec4* to);           /* 7F3CC834  the other way round */
s32 AngleFromTo(s32 from, s32 to);                                      /* 7F3CC8FC  0 up to 4095 */
s32 AngleWay(s32 from, s32 to);                                         /* 7F3CC908  the short way: -2047 to 2048 */
s32 AngleBetween(s32 a, s32 b);                                         /* 7F3CC924  0 to 2048 */
void PointAt(Vec4* to, Vec4* place, Angles* angles, f32 x, f32 y, f32 z);   /* 7F3CC940  x, y, z seen from there */
void ShortsToFloats(const s16* from, f32* to);                          /* 7F3CC990  four of them */
void FloatsToShorts(const f32* from, s16* to);                          /* 7F3CCA1C */
void VecAdd(const Vec4* a, const Vec4* b, Vec4* to);                    /* 7F3CCABC */
void ShortsAdd(const s16* a, const s16* b, s16* to);                    /* 7F3CCADC  three of them */

/* 0: neither way, 1: to the left of the wall, 2: to the right (guesses) */
INLINE s32 AngleSide(s32 to, s32 wall) {
    s32 way;

    if (wall < 0 || to < 0) {
        return 0;
    }
    way = AngleWay(to, wall);
    if (way > 0x380 || way < -0x380) {
        return 0;
    }
    return way >= 0 ? 1 : 2;
}

#endif
