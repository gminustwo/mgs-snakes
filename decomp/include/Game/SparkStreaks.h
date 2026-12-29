#ifndef GAME_SPARKSTREAKS_H
#define GAME_SPARKSTREAKS_H

#include "Engine/Actor.h"
#include "Engine/Prim.h"

/* What NewSparkDots makes, but each spark is a line from where it is back along its way. */
typedef struct SparkStreaks {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    s32 mCount;                     /* 0x34 */
    f32 mSpeed;                     /* 0x38  the fastest at the start */
    f32 mFall;                      /* 0x3C  how much faster they fall after each frame */
    s32 mLife;                      /* 0x40  goes down by 5 a frame; their alpha is never more than that */
    f32 mTime;                      /* 0x44  the part of the next frame that is over */
    Vec4 mVelocities[1];            /* 0x48  mCount */
} SparkStreaks;
CHECK_OFFSETOF(SparkStreaks, mVelocities, 0x48);

/* They fly along z of the matrix, turned by up to half of spread each way. color: 0 to 255. */
SparkStreaks* NewSparkStreaks(s32 count, Matrix* at, Angles* spread, const Vec4* color, s32 life, f32 fall, f32 speed);     /* 7F3D1644 */

#endif
