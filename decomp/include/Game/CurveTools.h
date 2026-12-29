#ifndef GAME_CURVETOOLS_H
#define GAME_CURVETOOLS_H

#include "Engine/Math.h"
#include "Engine/Prim.h"

/* What the scenes' effects behind 7F403000 share: chance, degrees, vectors with the result first, and curves through points. */

u16 RandomBelow(u16 count);                                     /* 7F409B48  0 to count - 1 */
u16 RandomDegrees(void);                                        /* 7F409BB0  0 to 359 */
f32 SinDegrees(u16* angle);                                     /* 7F409BD8  brings the angle itself below 360 first */
void VectorCopy(Vec4* to, const Vec4* from);                    /* 7F409C10 */
void VectorNormalize(Vec4* to, Vec4* from);                     /* 7F409C34 */
f32 VectorDistance(const Vec4* a, const Vec4* b);               /* 7F409C60 */
f32 VectorLength(const Vec4* v);                                /* 7F409C80 */
void VectorScale(Vec4* to, Vec4* from, f32 scale);              /* 7F409CDC */
void VectorSubtract(Vec4* to, Vec4* a, Vec4* b);                /* 7F409D08  a - b */
void VectorAdd(Vec4* to, Vec4* a, Vec4* b);                     /* 7F409D3C */
s32 ToTexCoord(f32 part);                                       /* 7F409D70  4096 is the whole picture */
Prim* EffectPrimEnd(Prim* prim);                                /* 7F409D94  returns NULL */

/* A natural cubic spline through count points in space. at: how far along each point is, 0 to 1; bendX, bendY, bendZ: a sixth of the
 * second derivatives; steps, sums: room for count numbers each. */
void CurveMake(s32 count, const f32* x, const f32* y, const f32* z, f32* bendX, f32* bendY, f32* bendZ, f32* at, f32* steps,
    f32* sums);                                                 /* 7F409FA4 */
void CurvePointAt(s32 count, const f32* at, const f32* x, const f32* y, const f32* z, const f32* bendX, const f32* bendY,
    const f32* bendZ, f32* toX, f32* toY, f32* toZ, f32 part);  /* 7F40A1E0 */

#endif
