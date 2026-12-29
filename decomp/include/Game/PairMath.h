#ifndef GAME_PAIRMATH_H
#define GAME_PAIRMATH_H

#include "Engine/Math.h"

/* Small functions that the effects from 7F44CA80 to 7F45C98C share: vectors by the processor's paired singles, all four numbers of them, and
   random numbers with a state of their own. */

/* Game/PairMath.c */
void PairAdd(Vec4* to, const Vec4* a, const Vec4* b);                   /* 7F44CA80  a + b */
void PairSubtract(Vec4* to, const Vec4* a, const Vec4* b);              /* 7F44CAA4  a - b */
void PairApply(Vec4* to, const Matrix* by, const Vec4* from);           /* 7F44CAC8  a vector by a matrix */
f32 PairRandomBothWays(void);                                           /* 7F44CB1C  -1 up to 1 */
u32 PairRandom(void);                                                   /* 7F44CB58  the next one, 32 bits */
void PairShowBall(Vec4* at, f32 radius, s32 color);                     /* 7F44CB7C  does nothing: it showed a ball (a guess) */

/* Game/SpiralPuffs.c */
f32 PairRandom01(void);                                                 /* 7F44CE8C  0 up to 1 */
void PairTranspose(Matrix* to, const Matrix* from);                     /* 7F44D220  rows and columns swapped; to is usually a prim's */

/* Game/RingPuffs.c */
void PairScale(Vec4* to, const Vec4* from, f32 scale);                  /* 7F44D538 */

#endif
