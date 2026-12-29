#ifndef GAME_STREAKMATH_H
#define GAME_STREAKMATH_H

#include "Engine/Math.h"

/* Small functions that the effects from 7F455C54 on share (Game/StreakMath.c). Where a vector is made its w becomes 1. */
s32 RandomWhole(s32 low, s32 high);                               /* 7F4555B0  a random number, both ends included */
f32 RandomTimes(s32 low, s32 high, f32 scale);                     /* 7F455620  the same times scale */
f32 VecApart(const Vec4* a, const Vec4* b);                         /* 7F4556C4  how far apart they are */
void VecMix(Vec4* to, const Vec4* from, const Vec4* goal, f32 part);    /* 7F4556F0  a point between two; w stays as it was */
void VecAcross(Vec4* to, const Vec4* from, const Vec4* goal, const Vec4* eye, f32 length);  /* 7F45573C  across a line, as the eye sees it */
void VecTurnYZ(Vec4* v, f32 angle);                                 /* 7F455800  turned about x, not quite: its length changes a little */
void VecTurnYX(Vec4* v, f32 angle);                                 /* 7F455884  about z, likewise */
void VecsScatter(Vec4* to, const Vec4* way, s32 spread, u16 count, f32 length);     /* 7F455908  directions near a way; spread: tenths of a degree */
void VecAlong(Vec4* to, const Vec4* from, const Vec4* way, f32 length);     /* 7F455A50  so far from a point along a way */
void VecTowards(Vec4* to, const Vec4* goal, const Vec4* from, f32 length);  /* 7F455AC8  so far from a point towards another */
void ColorToFloats(f32* to, u32 color, s32 kind);                   /* 7F455B50  its bytes from the highest; kind 0, 2: all four, 1, 3: the first three */

#endif
