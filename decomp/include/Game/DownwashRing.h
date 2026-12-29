#ifndef GAME_DOWNWASHRING_H
#define GAME_DOWNWASHRING_H

#include "Engine/Actor.h"
#include "Engine/Prim.h"

/* A ring of blown snow around a place: a strip of 26 pairs of points, the outer edge above the inner one. Game/Downwash moves four. */
typedef struct DownwashRing {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    f32 mRadius;                    /* 0x34  at the start */
    Vec4 mPlace;                    /* 0x38 */
    s16 mAlpha;                     /* 0x48 */
} DownwashRing;
CHECK_SIZEOF(DownwashRing, 0x4C);

/* place NULL: a mistake makes that 1, ?, ?, ? */
DownwashRing* NewDownwashRing(void* unused, s32 unused2, const Vec4* place, s16 alpha);                             /* 7F3CECF4 */
/* Every point of the inner edge is radius away, up to 250 more; the outer one lies width further out and height higher. angle: radians. */
void DownwashRingSet(void* ring, f32 radius, f32 width, f32 height, s32 alpha, f32 angle);                      /* 7F3CEDFC */

#endif
