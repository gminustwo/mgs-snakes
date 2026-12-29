#ifndef GAME_SPARKDOTS_H
#define GAME_SPARKDOTS_H

#include "Engine/Actor.h"
#include "Engine/Prim.h"

/* Dots that fly apart from a place, slow down and fall. They go when their time is over. */
typedef struct SparkDots {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    s32 mPieces;                    /* 0x34 */
    s32 mCount;                     /* 0x38 */
    f32 mSpeed;                     /* 0x3C  the fastest at the start */
    f32 mFall;                      /* 0x40  how much faster they fall after each frame */
    s32 mLife;                      /* 0x44  goes down by 5 a frame; their alpha is never more than that */
    s32 mFrames;                    /* 0x48  so far: they are hidden during the first two */
    f32 mTime;                      /* 0x4C  the part of the next frame that is over */
    Vec4 mVelocities[1];            /* 0x50  mCount */
} SparkDots;
CHECK_OFFSETOF(SparkDots, mVelocities, 0x50);

/* They fly along z of the matrix, turned by up to half of spread each way. color: 0 to 255. count is rounded up to the next 64. */
SparkDots* NewSparkDots(s32 count, Matrix* at, Angles* spread, const Vec4* color, s32 life, f32 fall, f32 speed);    /* 7F3CE40C */

#endif
