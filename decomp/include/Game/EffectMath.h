#ifndef GAME_EFFECTMATH_H
#define GAME_EFFECTMATH_H

#include "Engine/Math.h"

/* Small functions that the effects from 7F3DA498 on share. 7F3DACF4 to 7F3DAE20 are in Game/SpreadWaves.c, 7F3DBFBC to 7F3DC060 in
   Game/LightRays.c. */

/* Vectors: x, y and z; w becomes 1 (0 after EffectDirection). */
void EffectScale(Vec4* to, Vec4* from, f32 scale);          /* 7F3DACF4  a vector times a number */
void EffectDirection(Vec4* to, Vec4* from);                 /* 7F3DAD28  its direction, 1 long; 0 if it is shorter than 0.0001 */
f32 EffectRoot(f32 x);                                      /* 7F3DADD4  a square root, 0 for what has none */
f32 EffectSpeed(void);                                      /* 7F3DAE20  how fast the effects run now, 0.1 to 10: usually 1 */
void EffectCross(Vec4* to, Vec4* a, Vec4* b);               /* 7F3DBFBC  the cross product */
void EffectSubtract(Vec4* to, Vec4* a, Vec4* b);            /* 7F3DC020  a - b */
void EffectAdd(Vec4* to, Vec4* a, Vec4* b);                 /* 7F3DC060  a + b */
f32 EffectDistance(Vec4* a, Vec4* b);                       /* 7F3E39E8 (Game/Headlight.c)  how far apart they are */

f32 CurveAt(f32* curve, f32 at);                            /* 7F3DFC4C (Game/EffectTables.c)  a value from a table of 21, at: 0 to 1; NULL: a usual table */
u32 BlendOf(s32 number);                                    /* 7F3DFCE8  the ways to blend: 0x44, 0x48, 0x42 .. (Prim.mAlpha) */

#endif
