#ifndef GAME_FIRE_H
#define GAME_FIRE_H

#include "Engine/Math.h"

/* One flame of such a fire; Game/RoadFire.c has the same. */
typedef struct Flame {
    Vec4 mVelocity;                 /* 0x00 */
    f32 mSize;                      /* 0x10 */
    f32 mAngle;                     /* 0x14  radians */
    f32 mTurn;                      /* 0x18  per frame */
} Flame;
CHECK_SIZEOF(Flame, 0x1C);

/* max, min: the box it burns in, seen from the matrix. state: 1 while the matrix can be followed, 2: it stays where it is then. */
void* NewFire(Matrix* matrix, Vec4* max, Vec4* min, s32* state, s32 crackles);      /* 7F17BFA0 */

#endif
